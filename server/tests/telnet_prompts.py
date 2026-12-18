"""Run python3 server/tests/telnet_prompts.py PORT against an isolated local DD4.

Use an empty player directory copied from player_skeleton. The test makes a
temporary level-one character and quits before the character can be saved.
"""
import secrets
import socket
import string
import sys
from time import monotonic

from mudlet_gui import collect

GA = b"\xff\xf9"
DEFAULT = b"[Mud School]>"
PAGER = b"[Please type (c)ontinue"
PROMPT = b"TestPrompt>"


def expect(sock, text, markers=1, after=b""):
    # TCP can split the prompt and its marker across reads. Allow time for
    # the training room's initial delay before the next command runs.
    end = monotonic() + 10
    buf = b""
    while (after or text not in buf) and monotonic() < end:
        buf += collect(sock, 0.2)
        if after and after in buf:
            buf = buf.split(after, 1)[1]
            after = b""
    buf += collect(sock, 0.15)
    assert not after, (after, buf[-160:])
    assert text in buf, (text, buf[-160:])
    # An ambient room message can bring its own prompt during the read.
    if text in (DEFAULT, PROMPT, PAGER):
        prompts = (DEFAULT, PROMPT, PAGER)
        markers *= sum(buf.count(prompt) for prompt in prompts)
    assert buf.count(GA) == markers and GA + GA not in buf, (text, markers, buf[-160:])
    if markers:
        assert buf.endswith(GA) and buf[-3:-2] not in (b"\n", b"\r"), buf[-160:]


def check(port):
    with socket.create_connection(("127.0.0.1", port), 4) as sock:
        def command(line, text, markers=1, after=b""):
            sock.sendall(line.encode("ascii") + b"\r\n")
            expect(sock, text, markers, after)

        expect(sock, b"Enter thy Name:")
        name = "Test" + "".join(secrets.choice(string.ascii_lowercase) for _ in range(5))
        command(name, b"Did I get that right")
        command("y", b"Give me a password")
        password = secrets.token_hex(6)
        command(password, b"retype the password")
        command(password, b"enable colour?")
        command("n", b"create your character")
        command("", b"choose a race")
        command("h", b"choose this race")
        command("y", b"Male, female or neuter?")
        command("m", b"want this gender?")
        command("y", b"choose a class")
        command("warrior", b"want this class?")
        command("y", b"begin rolling")
        command("", b"Accept?")
        command("y", b"begin your training")
        command("", DEFAULT)
        print("PASS login, character creation and default prompt")

        command("prompt TestPrompt>", PROMPT)
        command("inventory", PROMPT, after=b"You are carrying")
        command("pagelen 10", PROMPT, after=b"Page pause set")
        command("help changes", PAGER)
        command("", PAGER)
        command("q", PROMPT)
        command("config -telnetga", PROMPT, 0, after=b"Telnetga is now OFF")
        command("inventory", PROMPT, 0, after=b"You are carrying")
        command("help changes", PAGER, 0)
        command("q", PROMPT, 0)
        command("config +telnetga", PROMPT, after=b"Telnetga is now ON")
        command("config -prompt", b"OFF", 0, after=b"Prompt is now ")
        command("help changes", PAGER)
        command("q", b"\n\r", 0)
        command("config +prompt", PROMPT)
        print("PASS custom prompt, paging and independent TELNETGA and PROMPT switches")

        sock.sendall(b"quit\r\n")
        sock.settimeout(5)
        goodbye = b""
        while chunk := sock.recv(16384):
            goodbye += chunk
        assert GA not in goodbye, goodbye[-160:]
        print("PASS no prompt at disconnect")


if __name__ == "__main__":
    check(int(sys.argv[1]))
