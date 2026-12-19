-- Disposable receiver for DDMap 1. Run with Lua 5.1 and Mudlet's yajl.
-- No native map calls, profile writes, pathfinding or movement events.
local json = require("yajl")
local function token(v)
  return type(v) == "string" and #v == 32 and v:match("^[a-f0-9]+$")
end
local function key(v)
  return type(v) == "string" and #v <= 64 and v:match("^[a-z0-9_-]+$")
end
local function integer(v, lo, hi)
  return type(v) == "number" and v >= lo and v <= hi and v == math.floor(v)
end
local function decimal(v)
  return type(v) == "string" and #v <= 20 and v:match("^%d+$")
     and (#v == 1 or v:sub(1,1) ~= "0")
     and (#v < 20 or v <= "18446744073709551615")
end
local function earlier(a,b)
  return #a < #b or (#a == #b and a < b)
end
local function checksum(h, data)
  local all = table.concat({h.session,h.id,h.kind,h.area,h.layout,h.revision},"|") .. "\n" .. data
  local a,b = 1,0
  for i=1,#all do
    a = (a + all:byte(i)) % 65521
    b = (b + a) % 65521
  end
  return b * 65536 + a
end

local function verify(h, data)
  local rooms, edges, areas, handles = {}, {}, {}, {}
  local nr, ne, na = 0,0,0
  local pos = 1
  while pos <= #data do
    local last = assert(data:find("\n",pos,true))
    local row = data:sub(pos,last-1)
    assert(row:sub(1,1) == "[" and row:sub(-1) == "]")
    local r = json.to_value(row)
    pos = last + 1
    if r[1] == "a" then
      assert(h.kind == "list" and #r == 4 and key(r[2]) and type(r[3]) == "string" and token(r[4]))
      assert(not areas[r[2]] and not handles[r[4]])
      areas[r[2]], handles[r[4]], na = r, true, na+1
    elseif r[1] == "r" then
      assert(h.kind == "area" and #r == 10 and not rooms[r[2]])
      assert(integer(r[2],1,2147483647) and integer(r[3],1,2147483647))
      for j=4,6 do assert(integer(r[j],-1000000,1000000)) end
      assert(integer(r[7],0,255) and type(r[8]) == "string" and integer(r[9],0,1)
        and type(r[10]) == "string")
      rooms[r[2]], nr = r, nr+1
    else
      assert(r[1] == "e" and h.kind == "area" and rooms[r[2]] and r[3]:match("^[neswud]$"))
      assert(integer(r[4],1,2147483647) and integer(r[5],1,2147483647))
      assert(r[6] == "" or (key(r[6]) and r[6] ~= h.area))
      if #r ~= 6 then
        assert(r[6] == "" and #r >= 9 and #r <= 137 and #r % 2 == 1)
        for j=7,9 do assert(integer(r[j],0,1)) end
        for j=10,#r do assert(integer(r[j],-1000000,1000000)) end
      end
      local k = r[2] .. r[3]
      assert(not edges[k])
      edges[k],ne = r,ne+1
    end
  end
  assert(nr == h.rooms and ne == h.links and na == h.areas)
  local pending = {}
  for k,e in pairs(edges) do
    if e[6] == "" then
      assert(rooms[e[4]] and rooms[e[4]][3] == e[5])
    else
      -- Hold this direction until the matching remote generation is available.
      pending[k] = e
    end
  end
  for k in pairs(pending) do edges[k] = nil end
  return {revision=h.revision,layout=h.layout,rooms=rooms,edges=edges,pending=pending,areas=areas}
end

local function receiver(save)
  local session, stage, store
  local retired, seen, caches = {}, {}, {}
  local function receive(raw)
    assert(#raw + 5 <= 3072)
    local event, payload = raw:match("^DDMap%.(%a+) (.+)$")
    local msg = json.to_value(payload)
    assert(token(msg.session))
    if event == "Ready" then
      assert(not retired[msg.session] and msg.version == 1 and token(msg.character) and token(msg.world))
      assert(type(msg.temporary) == "boolean" and (msg.mode == "player" or (msg.mode == "test" and msg.temporary)))
      if msg.session == session then return end
      if session then retired[session] = true end
      session,stage,seen = msg.session,nil,{}
      local k = msg.world .. "/" .. msg.character
      store = not msg.temporary and caches[k] or {}
      if not msg.temporary then caches[k] = store end
      return
    end
    if not session or msg.session ~= session then return end
    if event == "Reset" then
      retired[session] = true
      session,stage,store = nil,nil,nil
      return
    end
    if event == "Unavailable" then return end
    assert(token(msg.id))
    if event == "Begin" then
      if seen[msg.id] then
        if stage and stage.h.id == msg.id then assert(stage.raw == raw) end
        return
      end
      seen[msg.id] = true
      assert(integer(msg.pages,0,128) and integer(msg.bytes,0,3072*msg.pages))
      assert(integer(msg.areas,0,512) and integer(msg.rooms,0,65536) and integer(msg.links,0,msg.rooms*6))
      assert(decimal(msg.layout) and decimal(msg.revision))
      assert((msg.kind == "list" and msg.area == "" and msg.layout == "0" and msg.rooms == 0)
          or (msg.kind == "area" and key(msg.area) and msg.layout ~= "0" and msg.areas == 0 and msg.rooms > 0))
      local previous = store[msg.area]
      assert(not previous or (not earlier(msg.revision,previous.revision) and not earlier(msg.layout,previous.layout)))
      stage = {h=msg,raw=raw,parts={}}
      return
    end
    if not stage or msg.id ~= stage.h.id then return end
    if event == "Cancel" then stage = nil return end
    local h,parts = stage.h,stage.parts
    if event == "Page" then
      assert(integer(msg.page,1,h.pages) and type(msg.data) == "string" and msg.data:sub(-1) == "\n")
      assert(not msg.data:find("[^\n -~]"))
      if parts[msg.page] then
        assert(parts[msg.page] == msg.data)
      else
        assert(msg.page == #parts+1)
        parts[msg.page] = msg.data
      end
      return
    end
    assert(event == "End" and #parts == h.pages)
    for k,v in pairs(h) do assert(msg[k] == v) end
    local data = table.concat(parts)
    assert(#data == h.bytes and msg.checksum == checksum(h,data))
    local copy = verify(h,data)
    assert(save(h.area,copy))
    store[h.area],stage = copy,nil
    return "DDMap.Ack",h.id
  end
  return function(raw)
    if raw == nil then return store end
    local ok,event,id = pcall(receive,raw)
    if not ok then stage = nil return false,event end
    return true,event,id
  end
end

local function replay(path, expected)
  local handle = receiver(function() return true end)
  local count = 0
  local raw = {}
  local ready = 'DDMap.Ready {"version":1,"session":"'..("a"):rep(32)..'","world":"'..("b"):rep(32)
    ..'","character":"'..("c"):rep(32)..'","mode":"player","temporary":false}'
  if not path:find("socket%.txt$") then assert(handle(ready)) end
  for line in io.lines(path) do
    raw[#raw+1] = line
    local ok,event = handle(line)
    assert(ok, tostring(#raw) .. " " .. tostring(event))
    if event then assert(event == "DDMap.Ack") count=count+1 end
  end
  assert(count == expected,count)
  local store = handle()
  for _,area in pairs(store) do
    for _,e in pairs(area.pending) do
      local other = store[e[6]]
      if expected > 1 then assert(other and other.rooms[e[4]][3] == e[5]) end
    end
  end
  print("PASS " .. count .. " accepted snapshots in " .. #raw .. " packets")
  return raw
end

local function faults(raw)
  local writable = true
  local handle = receiver(function() return writable end)
  local function pass(sequence)
    local ack = 0
    for _,line in ipairs(sequence) do
      local ok,event = handle(line)
      if ok and event then ack = ack+1 end
    end
    return ack
  end
  local ready,begin,one,two,ending = unpack(raw)
  assert(#raw == 5 and pass(raw) == 1)
  local good = handle().school
  assert(good and good.rooms[3700])
  local function retry(seq)
    local sid = json.to_value(ready:match(" (.*)")).session
    local id = json.to_value(begin:match(" (.*)")).id
    local h = json.to_value(begin:match(" (.*)"))
    local a,b = json.to_value(one:match(" (.*)")),json.to_value(two:match(" (.*)"))
    local sum = checksum(h,a.data..b.data)
    local serial = string.format("%032x",seq)
    h.id = serial
    local function change(s)
      return (s:gsub(id,serial):gsub('"checksum":'..sum,'"checksum":'..checksum(h,a.data..b.data)))
    end
    return change(begin),change(one),change(two),change(ending),sid
  end
  for i,trial in ipairs({
    function(b,x,y,e) return {b,y,x,e} end,
    function(b,x,y,e) return {b,x,e} end,
    function(b,x,y,e) return {b,x:sub(1,-6),y,e} end,
    function(b,x,y,e) return {b,x,(x:gsub("3700","3701")),y,e} end,
    function(b,x,y,e) return {b,x,y,(e:gsub('"checksum":%d+','"checksum":0'))} end,
    function(b,x,y,e) return {b,x..(" "):rep(3072),y,e} end,
    function(b,x,y,e,s) return {b,x,(y:gsub(s,("f"):rep(32))),e} end,
    function(b,x,y,e) return {b,x,two,e} end,
    function(b,x,y,e) return {b,x,y,(e:gsub('"rooms":37','"rooms":99'))} end,
    function(b,x,y,e) writable=false return {b,x,y,e} end,
  }) do
    assert(pass(trial(retry(i))) == 0 and handle().school == good,i)
  end
  writable=true
  local b,x,y,e,s = retry(20)
  assert(pass({b,b,x,x,y,e,e}) == 1 and handle().school ~= good)
  assert(pass(raw) == 0)
  local other = ready:gsub(s,("e"):rep(32))
  local c = json.to_value(ready:match(" (.*)")).character
  other=other:gsub(c,("f"):rep(32))
  b,x,y,e = retry(21)
  assert(pass({b,x,other,y,e,ready,one,two,ending}) == 0 and not handle().school)
  local h = {kind="area",rooms=1,links=1,areas=0,area="test"}
  local r = '["r",1,1,0,0,0,1,"Room",0,""]\n'
  assert(not pcall(verify,h,r..'["e",1,"n",2,1,""]\n'))
  assert(not pcall(verify,h,r..'["e",1,"n",1,2,""]\n'))
  assert(not pcall(verify,h,r..r))
  assert(not pcall(verify,h,r..'["bad"]\n'))
  assert(earlier("9007199254740992","9007199254740993"))
  print("PASS staged failures, idempotence, character switch, link references, retry and save failure")
end

-- The optional final input is a filtered Ready, Begin, two pages and End
-- from a local test login. Never capture a real player's traffic.
for _,path in ipairs(arg) do
  if path:find("socket%.txt$") then
    faults(replay(path,1))
  elseif path:find("full%.txt$") then
    replay(path,156)
  elseif path:find("pilots%.txt$") then
    replay(path,6)
  else
    replay(path,1)
  end
end
