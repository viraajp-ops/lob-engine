"""Tests itch_extract and itch_check on small hand-made ITCH files."""
import pathlib
import subprocess
import sys
import tempfile

EXTRACT, CHECK = sys.argv[1:3]
SECOND = 10**9


def frame(kind, locate, time, body=b""):
    message = kind + locate.to_bytes(2, "big") + bytes(2) + time.to_bytes(6, "big") + body
    return len(message).to_bytes(2, "big") + message


def system(code, seconds):
    return frame(b"S", 0, seconds * SECOND, code)


def directory(locate, symbol):
    return frame(b"R", locate, 1, symbol.ljust(8).encode() + bytes(20))


def add(locate, order, side, price):
    body = order.to_bytes(8, "big") + side + (100).to_bytes(4, "big") + bytes(8)
    return frame(b"A", locate, 34300 * SECOND, body + price.to_bytes(4, "big"))


def delete(locate, order):
    return frame(b"D", locate, 34400 * SECOND, order.to_bytes(8, "big"))


def day(close=57600, extra=b""):
    return (directory(1, "AAA") + directory(2, "BBB") + directory(3, "CCC")
            + system(b"Q", 34200)
            + add(1, 11, b"B", 100000) + add(1, 12, b"S", 100100)
            + add(2, 21, b"B", 200000) + add(3, 31, b"B", 300000)
            + delete(1, 12) + extra + system(b"M", close))


def run(command, data=None):
    return subprocess.run(command, input=data, capture_output=True)


with tempfile.TemporaryDirectory() as folder:
    a, b = pathlib.Path(folder, "a"), pathlib.Path(folder, "b")

    # Two stocks in one pass: each file holds its own messages and the system events.
    result = run([EXTRACT, "AAA", str(a), "BBB", str(b)], day() + bytes(2) + b"trailing")
    assert result.returncode == 0, result.stderr
    assert a.read_bytes() == (directory(1, "AAA") + system(b"Q", 34200)
                              + add(1, 11, b"B", 100000) + add(1, 12, b"S", 100100)
                              + delete(1, 12) + system(b"M", 57600))
    assert b.read_bytes() == (directory(2, "BBB") + system(b"Q", 34200)
                              + add(2, 21, b"B", 200000) + system(b"M", 57600))
    assert run([CHECK, "AAA", str(a)]).returncode == 0

    # Input that stops in the middle of a message must be an error.
    assert run([EXTRACT, "AAA", str(a)], day()[:-3]).returncode != 0
    assert run([EXTRACT, "AAA"], day()).returncode != 0

    def check(data, expected):
        a.write_bytes(data)
        result = run([CHECK, "AAA", str(a)])
        assert result.returncode != 0 and expected in result.stdout, result.stdout

    check(day()[:-3], b"CUT SHORT")
    check(day(close=46800), b"NOT A FULL")                 # 13:00 close
    check(day(extra=delete(1, 99)), b"failed 1")           # unknown order
    check(day(extra=frame(b"D", 1, 1)), b"malformed 1")    # too short
    a.write_bytes(day(extra=add(1, 13, b"S", 99900)))      # ask below the bid
    assert b"crossed 1" in run([CHECK, "AAA", str(a)]).stdout

print("ok")
