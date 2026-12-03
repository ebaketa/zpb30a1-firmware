#!/usr/bin/env python3
"""Battery test logger for the ZPB30A1 replacement firmware.

Polls BATTery:FETCh? at a fixed interval and writes one CSV row per sample.
Optionally sets up and starts the test first. Logging ends when the test
is DONE (the end reason and results are printed) or on Ctrl+C. The test
runs in the load itself: stopping the logger does not stop the test unless
--abort-on-exit is given.

Uses only the Python standard library (termios), so it runs on Linux and
macOS without extra packages.

Examples:
  battlog.py /dev/ttyACM1 -o cell1.csv --current 1 --cutoff 3.0 --start
  battlog.py /dev/ttyACM1 --interval 10          # log a running test
"""

import argparse
import csv
import datetime
import os
import select
import sys
import termios
import time

BAUD_RATES = {9600: termios.B9600, 19200: termios.B19200,
              38400: termios.B38400, 57600: termios.B57600,
              115200: termios.B115200}

FIELDS = ["timestamp", "voltage_V", "current_A", "capacity_Ah",
          "energy_Wh", "time_s", "state"]


class ScpiPort:
    """Line-based SCPI over a serial port (raw mode, 8N1)."""

    def __init__(self, path, baud, timeout):
        self.timeout = timeout
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
        attrs = termios.tcgetattr(self.fd)
        attrs[0] = 0                                    # iflag
        attrs[1] = 0                                    # oflag
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0                                    # lflag
        attrs[4] = attrs[5] = BAUD_RATES[baud]
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        termios.tcflush(self.fd, termios.TCIOFLUSH)
        self.buf = b""

    def close(self):
        os.close(self.fd)

    def write(self, line):
        os.write(self.fd, (line + "\n").encode("ascii"))

    def readline(self):
        deadline = time.monotonic() + self.timeout
        while b"\n" not in self.buf:
            left = deadline - time.monotonic()
            if left <= 0:
                raise TimeoutError("no response from the load")
            ready, _, _ = select.select([self.fd], [], [], left)
            if ready:
                self.buf += os.read(self.fd, 256)
        line, self.buf = self.buf.split(b"\n", 1)
        return line.decode("ascii", "replace").strip()

    def query(self, line):
        self.buf = b""
        termios.tcflush(self.fd, termios.TCIFLUSH)
        self.write(line)
        return self.readline()

    def command(self, line):
        """Send a command and raise if it queued an error."""
        self.write(line)
        err = self.query("SYST:ERR?")
        if not err.startswith("0,"):
            raise RuntimeError(f"{line}: {err}")


def parse_fetch(reply):
    parts = reply.split(",")
    if len(parts) != 6:
        raise ValueError(f"unexpected BATT:FETC? reply: {reply!r}")
    return parts


def main():
    ap = argparse.ArgumentParser(
        description="Log a ZPB30A1 battery test via BATTery:FETCh?.")
    ap.add_argument("port", help="serial port, e.g. /dev/ttyACM1")
    ap.add_argument("-b", "--baud", type=int, default=115200,
                    choices=sorted(BAUD_RATES))
    ap.add_argument("-i", "--interval", type=float, default=1.0,
                    help="seconds between samples (default 1)")
    ap.add_argument("-o", "--output", help="CSV file (default: stdout)")
    ap.add_argument("--current", type=float, help="discharge current in A")
    ap.add_argument("--cutoff", type=float, help="cut-off voltage in V")
    ap.add_argument("--time-limit", type=int, help="time limit in s, 0 = off")
    ap.add_argument("--capacity-limit", type=float,
                    help="capacity limit in Ah, 0 = off")
    ap.add_argument("--energy-limit", type=float,
                    help="energy limit in Wh, 0 = off")
    ap.add_argument("--start", action="store_true",
                    help="start the test (clears the results of a finished one)")
    ap.add_argument("--abort-on-exit", action="store_true",
                    help="send BATT:ABOR when the logger is stopped with Ctrl+C")
    ap.add_argument("--samples", type=int, default=0,
                    help="stop after this many samples (0 = until DONE)")
    args = ap.parse_args()

    port = ScpiPort(args.port, args.baud, timeout=2.0)
    out = open(args.output, "w", newline="") if args.output else sys.stdout
    try:
        idn = port.query("*IDN?")
        print(f"Connected: {idn}", file=sys.stderr)
        port.command("*CLS")

        settings = [("BATT:CURR", args.current),
                    ("BATT:STOP:VOLT", args.cutoff),
                    ("BATT:STOP:TIME", args.time_limit),
                    ("BATT:STOP:CAP", args.capacity_limit),
                    ("BATT:STOP:ENER", args.energy_limit)]
        for cmd, value in settings:
            if value is not None:
                port.command(f"{cmd} {value}")

        cfg = port.query("BATT:CURR?;STOP:VOLT?;TIME?;CAP?;ENER?").split(";")
        print(f"Current {cfg[0]} A, cut-off {cfg[1]} V, limits: "
              f"time {cfg[2]} s, capacity {cfg[3]} Ah, energy {cfg[4]} Wh "
              "(0 = off)", file=sys.stderr)

        if args.start:
            port.command("BATT:STAR")
            print("Test started.", file=sys.stderr)

        writer = csv.writer(out)
        writer.writerow(FIELDS)
        out.flush()

        count = 0
        next_t = time.monotonic()
        while True:
            parts = parse_fetch(port.query("BATT:FETC?"))
            stamp = datetime.datetime.now().isoformat(timespec="seconds")
            writer.writerow([stamp] + parts)
            out.flush()
            count += 1
            if parts[5] == "DONE":
                end = port.query("BATT:END?")
                print(f"Test done ({end}): {parts[2]} Ah, {parts[3]} Wh, "
                      f"{parts[4]} s", file=sys.stderr)
                break
            if args.samples and count >= args.samples:
                break
            next_t += args.interval
            time.sleep(max(0.0, next_t - time.monotonic()))
    except KeyboardInterrupt:
        if args.abort_on_exit:
            port.command("BATT:ABOR")
            print("\nStopped; test aborted (results kept in the load).",
                  file=sys.stderr)
        else:
            print("\nStopped logging; the test keeps running in the load.",
                  file=sys.stderr)
    except (RuntimeError, TimeoutError, ValueError) as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1
    finally:
        if out is not sys.stdout:
            out.close()
        port.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
