#!/usr/bin/env python3
"""Explicit-port, fail-closed Watchy-S3 v0.13 USB clock recovery."""
import argparse
from dataclasses import dataclass
import math
import re
import sys
import time

VID_PID = (0x303A, 0x1001)
MIN_EPOCH = 1735689600  # 2025-01-01 UTC
MAX_EPOCH = 4102444800  # 2100-01-01 UTC, exclusive
MAX_LINE = 2048
MAX_LINES = 64
STATUS_TIMEOUT = 4.0
TOKEN = re.compile(r"[A-Za-z0-9_]+=[A-Za-z0-9_+./-]+\Z")


class SyncError(Exception):
    pass


class PortMissing(SyncError):
    pass


class IdentityError(SyncError):
    pass


class ProtocolError(SyncError):
    pass


@dataclass(frozen=True)
class Status:
    epoch: int
    valid: bool
    sleep: bool
    pref_known: bool
    pref: bool
    time_source: str
    blocked: str
    host_pref_eligible: bool

    def summary(self):
        return ("STATUS epoch=%d valid=%d sleep=%d pref_known=%d pref=%d "
                "time_source=%s blocked=%s host_pref_eligible=%d") % (
                    self.epoch, self.valid, self.sleep, self.pref_known, self.pref,
                    self.time_source, self.blocked, self.host_pref_eligible)


def fields(line):
    result = {}
    for token in line.split():
        if not TOKEN.fullmatch(token):
            raise ProtocolError("invalid status token")
        key, value = token.split("=", 1)
        if key in result:
            raise ProtocolError("duplicate status key: " + key)
        result[key] = value
    return result


def uint(values, key):
    value = values.get(key, "")
    if not re.fullmatch(r"[0-9]{1,20}", value):
        raise ProtocolError("missing or invalid status field: " + key)
    return int(value)


def bit(values, key):
    if values.get(key) not in ("0", "1"):
        raise ProtocolError("missing or invalid status bit: " + key)
    return values[key] == "1"


def valid_epoch(epoch):
    return MIN_EPOCH <= epoch < MAX_EPOCH


def parse_header(line):
    prefix = "Zhiyu v013 staged "
    if not line.startswith(prefix):
        raise IdentityError("not the supported Zhiyu v013 application")
    values = fields(line[len(prefix):])
    if (values.get("app"), values.get("cap"), values.get("flash"), values.get("psram")) != (
            "10000", "3145728", "16777216", "0"):
        raise IdentityError("unexpected firmware partition/flash/PSRAM identity")
    return uint(values, "epoch")


def parse_status(line, header_epoch):
    values = fields(line)
    st = Status(uint(values, "epoch"), bit(values, "valid"), bit(values, "sleep"),
                bit(values, "pref_known"), bit(values, "pref"), values.get("time_source", ""),
                values.get("blocked", ""), bit(values, "host_pref_eligible"))
    if st.time_source not in ("none", "explicit", "rtc-warm", "rtc-deep") or not st.blocked:
        raise ProtocolError("missing/invalid time source or blocked reason")
    if st.valid:
        if (not valid_epoch(st.epoch) or not valid_epoch(header_epoch) or
                abs(st.epoch - header_epoch) > 2 or st.time_source == "none"):
            raise ProtocolError("inconsistent trusted clock status")
    elif st.epoch != 0 or header_epoch != 0 or st.time_source != "none":
        raise ProtocolError("inconsistent invalid clock status")
    if ((st.pref and not st.pref_known) or
            (st.sleep and not (st.valid and st.pref_known and st.pref)) or
            (st.host_pref_eligible and st.pref_known)):
        raise ProtocolError("inconsistent sleep preference/status")
    return st


def check_usb_port(port, ports):
    """Enumerate only for matching requested port metadata; open no other port."""
    matches = [p for p in ports if p.device.casefold() == port.casefold()]
    if not matches:
        raise PortMissing("requested COM port is absent")
    if len(matches) != 1 or (matches[0].vid, matches[0].pid) != VID_PID:
        raise IdentityError("requested port does not have USB VID:PID 303A:1001")


def pc_epoch(wall):
    value = wall()
    if not math.isfinite(value) or not valid_epoch(value):
        raise SyncError("PC UTC clock is outside the supported 2025-2099 range")
    return int(value)


class Session:
    def __init__(self, port, monotonic=time.monotonic, wall=time.time):
        self.port = port
        self.monotonic = monotonic
        self.wall = wall
        self.pending = bytearray()

    def discard_old_input(self):
        # Drop only host receive-queue data; never reset or toggle device lines.
        self.pending.clear()
        waiting = self.port.in_waiting
        if waiting > 8192:
            raise ProtocolError("too much unsolicited serial input")
        if waiting:
            self.port.read(waiting)

    def command(self, line):
        self.discard_old_input()
        payload = (line + "\n").encode("ascii")
        if self.port.write(payload) != len(payload):
            raise ProtocolError("short USB serial write")
        epoch = None
        deadline = self.monotonic() + STATUS_TIMEOUT
        line_count = 0
        while self.monotonic() < deadline and line_count < MAX_LINES:
            chunk = self.port.readline(MAX_LINE + 1)
            if not chunk:
                continue
            self.pending.extend(chunk)
            if len(self.pending) > MAX_LINE:
                raise ProtocolError("oversized USB response")
            if not self.pending.endswith(b"\n"):
                continue
            raw = bytes(self.pending).rstrip(b"\r\n")
            self.pending.clear()
            line_count += 1
            try:
                decoded = raw.decode("ascii")
            except UnicodeDecodeError:
                if epoch is not None:
                    raise ProtocolError("non-ASCII status response")
                continue
            if decoded.startswith("Zhiyu "):
                if epoch is not None:
                    raise ProtocolError("duplicate application status header")
                epoch = parse_header(decoded)
            elif decoded.startswith("sleep="):
                if epoch is None:
                    raise ProtocolError("sleep status without verified application header")
                return parse_status(decoded, epoch)
            elif decoded.startswith(("TIME rejected", "SLEEP rejected", "HOST PREF rejected", "SLEEP HOST rejected")):
                raise ProtocolError("firmware rejected requested command")
        raise ProtocolError("timed out waiting for complete v013 STATUS response")

    def recover(self, trust_pc_clock=False, restore_sleep=None, report=print):
        st = self.command("STATUS")
        report(st.summary())
        if not st.valid:
            if not trust_pc_clock:
                report("RTC invalid; no time written. Rerun with --trust-pc-clock after checking PC time.")
                return st
            start = self.monotonic()
            requested = pc_epoch(self.wall)
            # Verified status identifies the firmware; only now may T be sent.
            st = self.command("T%d" % requested)
            elapsed = self.monotonic() - start
            now = pc_epoch(self.wall)
            if (not st.valid or st.time_source != "explicit" or
                    st.epoch < requested or st.epoch - requested > elapsed + 2 or
                    abs(st.epoch - now) > 3 or abs(now - requested - elapsed) > 3):
                raise ProtocolError("RTC sync could not be verified; no sleep preference restored")
            report("RTC synchronized to checked PC UTC: %d" % st.epoch)
            report(st.summary())
        else:
            # Reporting is informational even if PC wall time is untrusted.
            now = pc_epoch(self.wall)
            report("RTC already valid (%s); observed watch-minus-PC skew %+d s; no time written." %
                   (st.time_source, st.epoch - now))
        if restore_sleep is not None:
            if st.pref_known:
                report("Device sleep preference already known; unchanged.")
            elif not st.host_pref_eligible:
                report("Device does not permit cold-start host preference restoration; unchanged.")
            elif st.blocked != "pref-unknown":
                report("Device reports an additional sleep blocker; preference unchanged.")
            elif not trust_pc_clock:
                report("No verified PC-clock consent; sleep preference unchanged.")
            else:
                if abs(st.epoch - pc_epoch(self.wall)) > 3:
                    report("Clock skew exceeds 3 s; sleep preference unchanged.")
                    return st
                desired = restore_sleep == "on"
                st = self.command("SLEEP HOST " + restore_sleep.upper())
                if not st.valid or not st.pref_known or st.pref != desired:
                    raise ProtocolError("host preference restoration could not be verified")
                report("Explicitly requested cold-start sleep preference restored: " + restore_sleep)
                report(st.summary())
        return st


def open_serial(port, serial_module):
    # Configure modem flags before open. No DTR/RTS pulses, break, reset, or bootloader calls.
    s = serial_module.Serial(port=None, baudrate=115200, timeout=0.2, write_timeout=1.0,
                             dsrdtr=False, rtscts=False, xonxoff=False)
    try:
        s.dtr = False
        s.rts = False
        s.port = port
        s.open()
    except BaseException:
        s.close()
        raise
    return s


def run(args, ports, opener, report=print, monotonic=time.monotonic, wall=time.time, pause=time.sleep,
        serial_errors=(OSError,)):
    deadline = monotonic() + args.watch_seconds
    transient_errors = (PortMissing,) + serial_errors
    first = True
    while first or monotonic() < deadline:
        first = False
        try:
            check_usb_port(args.port, ports())
            serial_port = opener(args.port)
            try:
                Session(serial_port, monotonic, wall).recover(
                    args.trust_pc_clock, args.restore_sleep, report)
            finally:
                serial_port.close()
        except transient_errors as exc:
            if not args.watch_seconds:
                raise SyncError("Port unavailable or busy; close other serial monitors and try again") from exc
            report("Requested port unavailable; waiting for reconnect.")
        # Identity/protocol failures are not treated as normal reconnects.
        if not args.watch_seconds or monotonic() >= deadline:
            return
        pause(min(args.interval, max(0, deadline - monotonic())))


def parse_args(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--port", required=True, help="explicit Windows COM port, e.g. COM4")
    p.add_argument("--trust-pc-clock", action="store_true",
                   help="I checked the PC UTC clock and permit filling an invalid watch RTC")
    p.add_argument("--restore-sleep", choices=("on", "off"),
                   help="optional explicit cold-start preference; never overrides a known device preference")
    p.add_argument("--watch-seconds", type=int, default=0,
                   help="optional bounded reconnect/poll session (0=one attempt, max 3600)")
    p.add_argument("--interval", type=float, default=10, help="monitor poll interval, 5-60s")
    args = p.parse_args(argv)
    if not re.fullmatch(r"COM[1-9][0-9]*", args.port, re.IGNORECASE):
        p.error("--port must be a Windows COM port such as COM4")
    if args.restore_sleep and not args.trust_pc_clock:
        p.error("--restore-sleep requires --trust-pc-clock")
    if not 0 <= args.watch_seconds <= 3600 or not 5 <= args.interval <= 60:
        p.error("monitor window must be 0-3600 s, interval 5-60 s")
    return args


def main(argv=None):
    args = parse_args(argv)
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        print("Install pyserial in this Python environment: python -m pip install pyserial", file=sys.stderr)
        return 2
    try:
        run(args, list_ports.comports, lambda name: open_serial(name, serial),
            serial_errors=(OSError, serial.SerialException))
    except SyncError as exc:
        print("Stopped safely: " + str(exc), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main())
