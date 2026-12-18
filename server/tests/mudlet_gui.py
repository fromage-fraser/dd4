"""Check a local DD4 test instance without logging in.

Put the published version in server/DD_GUI.version and start DD4 from server/area.
Run python3 server/tests/mudlet_gui.py PORT VERSION against that instance.
"""
import json
import re
import socket
import sys
from time import monotonic

TTYPE = b"\xff\xfb\x18"
MUDLET = b"\xff\xfa\x18\x00MUDLET\xff\xf0"
ATCP = b"\xff\xfb\xc8"
NO_ATCP = b"\xff\xfc\xc8"
GMCP = b"\xff\xfd\xc9"
NO_GMCP = b"\xff\xfe\xc9"
HELLO = b'\xff\xfa\xc9Core.Hello {"client":"Mudlet","version":"5.1.2"}\xff\xf0'
URL = "https://www.dragons-domain.org/main/gui/DD_GUI.mpackage"


def collect(sock, duration, until=None):
    end = monotonic() + duration
    data = bytearray()
    while monotonic() < end:
        sock.settimeout(max(0.01, end - monotonic()))
        try:
            packet = sock.recv(16384)
        except socket.timeout:
            break
        assert packet, "Server closed during negotiation"
        data.extend(packet)
        if until and until in data:
            break
    return bytes(data)


def check(port, version, name, messages, expected):
    with socket.create_connection(("127.0.0.1", port), 4) as sock:
        result = collect(sock, 4, b"Enter thy Name: \xff\xf9")
        assert b"\xff\xfd\x18" in result, "Expected DO TTYPE"
        sock.sendall(TTYPE)
        result += collect(sock, 4, b"\xff\xfb\xc9")
        assert b"\xff\xfb\xc9" in result, "Expected WILL GMCP"
        sock.sendall(messages)
        result += collect(sock, 1.5)
        assert b"Enter thy Name: \xff\xf9" in result, "Missing GA on the name prompt"
        assert result.count(b"\xff\xf9") == 1, "Unexpected GA during negotiation"

    offers = re.findall(rb"\xff\xfa(.)Client\.GUI (.*?)\xff\xf0", result, re.S)
    assert result.count(b"Client.GUI") == len(offers) == int(expected is not None), (name, offers)
    if expected == "gmcp":
        protocol, payload = offers[0]
        assert protocol == b"\xc9" and json.loads(payload) == {"version": version, "url": URL}, offers
    if expected == "atcp":
        assert offers == [(b"\xc8", (version + "\n" + URL).encode())], offers
    print("PASS", name, flush=True)


if __name__ == "__main__":
    port, version = int(sys.argv[1]), sys.argv[2]
    cases = [
        ("normal Mudlet", MUDLET + NO_ATCP + GMCP + HELLO, "gmcp"),
        ("late terminal type", GMCP + MUDLET, "gmcp"),
        ("Core.Hello only", GMCP + HELLO, "gmcp"),
        ("both accepted", MUDLET + ATCP + GMCP + HELLO, "gmcp"),
        ("repeated negotiation", MUDLET + GMCP + HELLO * 2 + GMCP + ATCP + NO_GMCP, "gmcp"),
        ("ATCP fallback", MUDLET + ATCP + NO_GMCP, "atcp"),
        ("GMCP declined first", NO_GMCP + ATCP + MUDLET, "atcp"),
        ("both declined", MUDLET + NO_ATCP + NO_GMCP, None),
        ("still waiting for GMCP", MUDLET + ATCP, None),
        ("another client", MUDLET.replace(b"MUDLET", b"OTHER") + GMCP + HELLO.replace(b"Mudlet", b"Other"), None),
    ]
    for case in cases:
        check(port, version, *case)
