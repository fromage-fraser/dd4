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
  local fields = h.base and {h.session,h.id,h.area,h.base,h.layout,h.revision}
    or {h.session,h.id,h.kind,h.area,h.layout,h.revision}
  local all = table.concat(fields,"|") .. "\n" .. data
  local a,b = 1,0
  for i=1,#all do
    a = (a + all:byte(i)) % 65521
    b = (b + a) % 65521
  end
  return b * 65536 + a
end

local function verify(h, data, old)
  local gone, deleted = {}, {}
  local rooms, edges, areas, handles = {}, {}, {}, {}
  local nr, ne, na = 0,0,0
  local pos = 1
  while pos <= #data do
    local last = assert(data:find("\n",pos,true))
    local row = data:sub(pos,last-1)
    assert(row:sub(1,1) == "[" and row:sub(-1) == "]")
    local r = json.to_value(row)
    pos = last + 1
    if old and r[1] == "d" then
      assert(#r == 3 and integer(r[2],1,2147483647) and r[3]:match("^[neswud]$"))
      local k = r[2] .. r[3]
      assert((old.edges[k] or old.pending[k]) and not deleted[k])
      deleted[k] = true
    elseif old and r[1] == "x" then
      assert(#r == 3 and old.rooms[r[2]] and old.rooms[r[2]][3] == r[3] and not gone[r[2]])
      gone[r[2]] = true
    elseif r[1] == "a" then
      assert(h.kind == "list" and #r == 4 and key(r[2]) and type(r[3]) == "string" and token(r[4]))
      assert(not areas[r[2]] and not handles[r[4]])
      areas[r[2]], handles[r[4]], na = r, true, na+1
    elseif r[1] == "r" then
      assert((old or h.kind == "area") and #r == 10 and not rooms[r[2]])
      assert(integer(r[2],1,2147483647) and integer(r[3],1,2147483647))
      for j=4,6 do assert(integer(r[j],-1000000,1000000)) end
      assert(integer(r[7],0,255) and type(r[8]) == "string" and integer(r[9],0,1)
        and type(r[10]) == "string")
      rooms[r[2]], nr = r, nr+1
    else
      assert(r[1] == "e" and (old or h.kind == "area") and integer(r[2],1,2147483647) and r[3]:match("^[neswud]$"))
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
  if old then
    -- Merge into new tables. A rejected batch cannot alter a saved copy.
    for _,set in ipairs({old.edges,old.pending}) do
      for k,e in pairs(set) do
        assert(not (edges[k] and deleted[k]))
        if not deleted[k] and not edges[k] then edges[k] = e end
      end
    end
    for k,r in pairs(old.rooms) do
      assert(not rooms[k] or (not gone[k] and rooms[k][3] == r[3]))
      if not gone[k] and not rooms[k] then rooms[k] = r end
    end
  else
    assert(nr == h.rooms and ne == h.links and na == h.areas)
  end
  local pending = {}
  for k,e in pairs(edges) do
    assert(rooms[e[2]])
    if e[6] == "" then
      assert(rooms[e[4]] and rooms[e[4]][3] == e[5])
    else
      -- Hold this direction until the matching remote generation is available.
      pending[k] = e
    end
  end
  for k in pairs(pending) do edges[k] = nil end
  return {session=h.session,id=h.id,revision=h.revision,layout=h.layout,rooms=rooms,edges=edges,pending=pending,areas=areas}
end

local function receiver(save)
  local session, stage, store, target
  local retired, seen, caches, blocked = {}, {}, {}, {}
  local function accept(h,copy,raw)
    local previous = store[h.area]
    local rollback = previous and previous.session ~= session and
      (earlier(h.revision,previous.revision) or earlier(h.layout,previous.layout))
    -- The storage adapter keeps the displaced layer separately on rollback.
    copy.last = raw
    assert(save(h.area,copy,rollback and previous or nil))
    store[h.area],stage,blocked[h.area] = copy,nil,nil
    return "DDMap.Ack",h.id
  end
  local function receive(raw)
    target = stage and stage.h
    assert(#raw + 5 <= 3072)
    local event, payload = raw:match("^DDMap%.(%a+) (.+)$")
    local msg = json.to_value(payload)
    assert(token(msg.session))
    if event == "Ready" then
      assert(not retired[msg.session] and msg.version == 1 and token(msg.character) and token(msg.world))
      assert(type(msg.temporary) == "boolean" and (msg.mode == "player" or (msg.mode == "test" and msg.temporary)))
      if msg.session == session then return end
      if session then retired[session] = true end
      session,stage,seen,blocked = msg.session,nil,{},{}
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
    if event == "Unavailable" then
      if key(msg.area) and store[msg.area] then blocked[msg.area] = true end
      return
    end
    assert(token(msg.id))
    if event == "Cancel" then
      if stage and stage.h.id == msg.id then stage = nil end
      return
    end
    if event == "Delta" or event == "End" then
      local old = store[msg.area]
      if old and old.session == session and old.id == msg.id then
        target = msg
        assert(raw == old.last and not blocked[msg.area])
        return "DDMap.Ack",msg.id
      end
      if event == "Delta" then
        if seen[msg.id] then error("stale delta") end
        target = msg
        assert(not stage and key(msg.area) and token(msg.base))
        seen[msg.id] = true
        assert(old and old.session == session and old.id == msg.base and not blocked[msg.area])
        assert(decimal(msg.layout) and not earlier(msg.layout,old.layout))
        assert(decimal(msg.revision) and not earlier(msg.revision,old.revision))
        assert(type(msg.data) == "string" and msg.data:sub(-1) == "\n" and not msg.data:find("[^\n -~]"))
        assert(msg.kind == nil and msg.checksum == checksum(msg,msg.data))
        return accept(msg,verify(msg,msg.data,old),raw)
      end
    end
    if event == "Begin" then
      if seen[msg.id] then
        if stage and stage.h.id == msg.id then assert(stage.raw == raw) end
        return
      end
      target = msg
      seen[msg.id] = true
      assert(integer(msg.pages,0,128) and integer(msg.bytes,0,3072*msg.pages))
      assert(integer(msg.areas,0,512) and integer(msg.rooms,0,65536) and integer(msg.links,0,msg.rooms*6))
      assert(msg.base == nil and decimal(msg.layout) and decimal(msg.revision))
      assert((msg.kind == "list" and msg.area == "" and msg.layout == "0" and msg.rooms == 0)
          or (msg.kind == "area" and key(msg.area) and msg.layout ~= "0" and msg.areas == 0 and msg.rooms > 0))
      local previous = store[msg.area]
      assert(not previous or previous.session ~= session or
        (not earlier(msg.revision,previous.revision) and not earlier(msg.layout,previous.layout)))
      stage = {h=msg,raw=raw,parts={}}
      return
    end
    if not stage or msg.id ~= stage.h.id then
      if event == "End" and key(msg.area) and not seen[msg.id] then
        target = msg
        error("missing Begin")
      end
      return
    end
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
    return accept(h,verify(h,data),raw)
  end
  local function route(area,direction)
    local src = store and store[area]
    if not src or src.session ~= session or blocked[area] then return end
    local e = src.edges[direction] or src.pending[direction]
    if not e then return end
    local dest = e[6] == "" and src or store[e[6]]
    if dest and dest.session == session and not blocked[e[6]]
      and dest.rooms[e[4]] and dest.rooms[e[4]][3] == e[5] then return e end
  end
  return function(raw)
    if raw == nil then return store,route end
    local ok,event,id = pcall(receive,raw)
    if not ok then
      stage = nil
      if target and key(target.area) and not blocked[target.area] then
        blocked[target.area] = true
        return false,"DDMap.Repair",target.id
      end
      return false,event
    end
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
  assert(pass({b,b,x,x,y,e,e}) == 2 and handle().school ~= good)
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

local function same(a,b)
  if type(a) ~= "table" then return a == b end
  if type(b) ~= "table" then return false end
  for k,v in pairs(a) do if not same(v,b[k]) then return false end end
  for k in pairs(b) do if a[k] == nil then return false end end
  return true
end

local function updates(path)
  local raw,refs = {},{}
  for line in io.lines(path) do raw[#raw+1] = line end
  local oracle = receiver(function(_,copy) refs[#refs+1] = copy return true end)
  local ready = raw[1]
  local sid = json.to_value(ready:match(" (.*)")).session
  assert(oracle((ready:gsub(sid,("a"):rep(32)))))
  for line in io.lines((path:gsub("updates%.txt$","oracle.txt"))) do assert(oracle(line)) end
  local count,acks = 0,0
  local handle = receiver(function(area,copy)
    count = count + 1
    local ref = refs[count]
    assert(ref and copy.revision == ref.revision and copy.layout == ref.layout)
    for _,k in ipairs({"rooms","edges","pending"}) do assert(same(copy[k],ref[k]),area.."/"..k) end
    return true
  end)
  for i,line in ipairs(raw) do
    local ok,event = handle(line)
    assert(ok,"update "..i.." "..tostring(event))
    if event then
      assert(event == "DDMap.Ack")
      acks = acks + 1
      local store,route = handle()
      if store.school and store.school.pending["3725d"] then
        assert((route("school","3725d") ~= nil) == (store.midgaard.rooms[3001] ~= nil))
      end
    end
  end
  assert(count == #refs and count >= 13 and acks == count + 2)
  print("PASS "..count.." updated layers match fresh snapshots, two duplicate Acks, stale boundary quarantined")

  local first
  for i,line in ipairs(raw) do if line:match("^DDMap%.Delta ") then first = i break end end
  local d = raw[first]
  local msg = json.to_value(d:match(" (.*)"))
  for i,trial in ipairs({
    function() return (d:gsub(msg.base,("f"):rep(32))) end,
    function() return (d:gsub("Square","Broken")) end,
    function() return (d:gsub('"revision":"'..msg.revision..'"','"revision":"0"')) end,
    function() return d end,
    function() return (d:gsub("Square","Conflict")) end
  }) do
    local writable = true
    handle = receiver(function() return writable end)
    for j=1,first-1 do assert(handle(raw[j])) end
    if i == 4 then writable = false end
    if i == 5 then assert(handle(d)) end
    local store,route = handle()
    local old = store.midgaard
    local ok,request,id = handle(trial())
    assert(not ok and request == "DDMap.Repair" and id == msg.id)
    assert(store.midgaard == old and not route("midgaard","3001s"))
    assert(select(2,handle(trial())) ~= "DDMap.Repair")
  end
  print("PASS wrong base, damaged data, backwards revision, storage failure and conflicting retry")
end

local function rollback(path)
  local kept
  local handle = receiver(function(_,_,backup) kept = backup return true end)
  for line in io.lines(path) do assert(handle(line)) end
  local store,route = handle()
  assert(kept.revision == "3" and kept.rooms[3005] and store.midgaard.revision == "1")
  assert(not store.midgaard.rooms[3005] and not route("midgaard","3001s"))
  print("PASS restored backup in a fresh session, newer client layer preserved separately")
end

-- The optional final input is a filtered Ready, Begin, two pages and End
-- from a local test login. Never capture a real player's traffic.
for _,path in ipairs(arg) do
  if path:find("oracle%.txt$") then
    -- The update replay reads its own independent reference file.
  elseif path:find("updates%.txt$") then
    updates(path)
  elseif path:find("rollback%.txt$") then
    rollback(path)
  elseif path:find("socket%.txt$") then
    faults(replay(path,1))
  elseif path:find("full%.txt$") then
    replay(path,156)
  elseif path:find("pilots%.txt$") then
    replay(path,6)
  else
    replay(path,1)
  end
end
