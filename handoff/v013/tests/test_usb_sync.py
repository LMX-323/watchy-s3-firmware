import contextlib
import io
from pathlib import Path
import sys
import unittest
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import watchy_usb_sync as sync


NOW = 1798545600


def response(epoch=0, source="none", known=0, pref=0, sleep=0, eligible=1,
             version="v013", extra="", header_epoch=None):
    if header_epoch is None:
        header_epoch = epoch
    return (f"Zhiyu {version} staged app=10000 cap=3145728 flash=16777216 psram=0 "
            f"epoch={header_epoch} uptime_us=123 panel=1 busy=0 fault=0\r\n"
            f"sleep={sleep} valid={int(bool(epoch))} reset=1 wake=0 ext1=0 wake_record=0 "
            f"seq=0 epoch={epoch} prev_start_us=0 prev_target_us=0 boot_us=0 sync={epoch} "
            f"correction_known=0 correction_s=0 usb_host=1 fault=none pref_known={known} "
            f"pref={pref} time_source={source} blocked={'usb' if known else 'pref-unknown'} host_pref_eligible={eligible}{extra}\r\n")


class FakeClock:
    def __init__(self, now=NOW):
        self.elapsed = 0.0
        self.now = now

    def monotonic(self):
        return self.elapsed

    def wall(self):
        return self.now + self.elapsed

    def pause(self, amount):
        self.elapsed += amount


class FakePort:
    def __init__(self, clock, replies=None):
        self.clock = clock
        self.replies = replies or {}
        self.buffer = bytearray()
        self.commands = []
        self.closed = False

    @property
    def in_waiting(self):
        return len(self.buffer)

    def read(self, n):
        data = self.buffer[:n]
        del self.buffer[:n]
        return bytes(data)

    def write(self, data):
        command = data.decode("ascii").strip()
        self.commands.append(command)
        lines = self.replies.get(command, "")
        if callable(lines):
            lines = lines()
        self.buffer.extend(lines.encode("ascii"))
        return len(data)

    def readline(self, size):
        if not self.buffer:
            self.clock.pause(0.2)
            return b""
        try:
            end = self.buffer.index(10) + 1
        except ValueError:
            end = len(self.buffer)
        return self.read(min(end, size))

    def close(self):
        self.closed = True


class UsbSyncTests(unittest.TestCase):
    def session(self, mapping, clock=None):
        self.clock = clock or FakeClock()
        self.port = FakePort(self.clock, mapping)
        return sync.Session(self.port, self.clock.monotonic, self.clock.wall)

    def test_valid_time_never_changed(self):
        s = self.session({"STATUS": response(NOW - 20, "rtc-warm", 1, 1, 1, 0)})
        logs = []
        st = s.recover(True, report=logs.append)
        self.assertTrue(st.valid)
        self.assertEqual(self.port.commands, ["STATUS"])
        self.assertIn("-20 s", logs[1])
        self.assertIn("pref_known=1", logs[0])

    def test_invalid_consent_absent(self):
        s = self.session({"STATUS": response()})
        self.assertFalse(s.recover(report=lambda _: None).valid)
        self.assertEqual(self.port.commands, ["STATUS"])

    def test_invalid_sync_exactly_once_then_valid(self):
        s = self.session({"STATUS": response(), "T"+str(NOW): response(NOW, "explicit")})
        self.assertTrue(s.recover(True, report=lambda _: None).valid)
        self.assertEqual(self.port.commands, ["STATUS", "T"+str(NOW)])
        self.port.replies["STATUS"] = response(NOW, "rtc-warm")
        s.recover(True, report=lambda _: None)
        self.assertEqual(self.port.commands, ["STATUS", "T"+str(NOW), "STATUS"])

    def test_wrong_version_and_board(self):
        for reply in (response(version="v012"), response().replace("psram=0", "psram=8"),
                      response().replace("app=10000", "app=210000")):
            s = self.session({"STATUS": reply})
            with self.assertRaises(sync.IdentityError):
                s.recover(True)
            self.assertEqual(self.port.commands, ["STATUS"])

    def test_malformed_status_fail_closed(self):
        cases = [response(extra=" valid=1"), response().replace("pref_known=0 ", ""),
                 response(NOW, "none"), response().replace("sleep=0", "sleep=1"),
                 response().replace("pref=0", "pref=1"),
                 response().replace("host_pref_eligible=1", "host_pref_eligible=2"),
                 response(NOW, "explicit", header_epoch=NOW+9),
                 response().split("\n")[1] + "\n"]
        for reply in cases:
            with self.subTest(reply=reply):
                s = self.session({"STATUS": reply})
                with self.assertRaises(sync.ProtocolError):
                    s.recover(True)
                self.assertEqual(self.port.commands, ["STATUS"])

    def test_timeout_no_mutation(self):
        s = self.session({"STATUS": ""})
        with self.assertRaises(sync.ProtocolError):
            s.recover(True)
        self.assertEqual(self.port.commands, ["STATUS"])
        self.assertGreaterEqual(self.clock.elapsed, sync.STATUS_TIMEOUT)

    def test_untrusted_pc_range_fail_closed(self):
        for value in (sync.MIN_EPOCH-1, sync.MAX_EPOCH, float("nan")):
            s = self.session({"STATUS": response()}, FakeClock(value))
            with self.assertRaises(sync.SyncError):
                s.recover(True)
            self.assertEqual(self.port.commands, ["STATUS"])

    def test_restore_after_verified_sync(self):
        for choice in ("on", "off"):
            flag = int(choice == "on")
            s = self.session({"STATUS": response(),
                              "T"+str(NOW): response(NOW, "explicit"),
                              "SLEEP HOST "+choice.upper(): response(NOW, "explicit", 1, flag, flag, 0)})
            st = s.recover(True, choice, report=lambda _: None)
            self.assertTrue(st.pref_known)
            self.assertEqual(st.pref, bool(flag))
            self.assertEqual(self.port.commands, ["STATUS", "T"+str(NOW), "SLEEP HOST "+choice.upper()])

    def test_preference_known_never_overwritten(self):
        s = self.session({"STATUS": response(NOW, "rtc-warm", 1, 0, 0, 0)})
        s.recover(True, "on", report=lambda _: None)
        self.assertEqual(self.port.commands, ["STATUS"])

    def test_preference_ineligible_or_skewed_not_written(self):
        for reply in (response(NOW, "rtc-warm", eligible=0), response(NOW-10, "explicit")):
            s = self.session({"STATUS": reply})
            s.recover(True, "on", report=lambda _: None)
            self.assertEqual(self.port.commands, ["STATUS"])

    def test_sync_unverified_no_preference(self):
        s = self.session({"STATUS": response(), "T"+str(NOW): response(NOW+11, "explicit")})
        with self.assertRaises(sync.ProtocolError):
            s.recover(True, "on")
        self.assertEqual(self.port.commands, ["STATUS", "T"+str(NOW)])

    def test_firmware_reject_no_retry(self):
        s = self.session({"STATUS": response(NOW, "explicit"),
                          "SLEEP HOST ON": "HOST PREF rejected\n"+response(NOW,"explicit",1,0,0,0)})
        with self.assertRaises(sync.ProtocolError):
            s.recover(True, "on", report=lambda _: None)
        self.assertEqual(self.port.commands, ["STATUS", "SLEEP HOST ON"])

    def test_usb_wrong_vid_no_open(self):
        args = sync.parse_args(["--port", "COM4", "--trust-pc-clock"])
        ports = lambda: [SimpleNamespace(device="COM4", vid=0x303A, pid=0x1002)]
        with self.assertRaises(sync.IdentityError):
            sync.run(args, ports, lambda _: self.fail("wrong VID/PID device opened"))

    def test_monitor_retry_and_no_repeat_time(self):
        clock = FakeClock()
        args = sync.parse_args(["--port", "COM4", "--trust-pc-clock", "--watch-seconds", "11", "--interval", "5"])
        attempts = []
        opened = []
        def ports():
            attempts.append(clock.monotonic())
            if len(attempts) == 1:
                return []
            return [SimpleNamespace(device="COM4", vid=0x303A, pid=0x1001)]
        def opener(name):
            self.assertEqual(name, "COM4")
            now = int(clock.wall())
            mapping = {"STATUS": response(now, "rtc-warm")}
            if not opened:
                mapping = {"STATUS": response(), "T"+str(now): response(now, "explicit")}
            fake = FakePort(clock, mapping)
            opened.append(fake)
            return fake
        sync.run(args, ports, opener, lambda _: None, clock.monotonic, clock.wall, clock.pause)
        self.assertGreaterEqual(len(opened), 2)
        writes = [cmd for p in opened for cmd in p.commands if cmd.startswith("T")]
        self.assertEqual(writes, ["T"+str(NOW+5)])
        self.assertTrue(all(p.closed for p in opened))

    def test_open_deasserted_modem_lines(self):
        calls = []
        class Serial:
            def __init__(self, **kw):
                calls.append(kw)
            def open(self):
                calls.append((self.port, self.dtr, self.rts))
        sync.open_serial("COM4", SimpleNamespace(Serial=Serial))
        self.assertIsNone(calls[0]["port"])
        self.assertEqual(calls[1], ("COM4", False, False))

    def test_stale_input_discarded(self):
        s = self.session({"STATUS": ""})
        self.port.buffer.extend(response().encode("ascii"))
        with self.assertRaises(sync.ProtocolError):
            s.recover(True)
        self.assertEqual(self.port.commands, ["STATUS"])

    def test_no_implicit_preference_on_cold_recovery(self):
        s = self.session({"STATUS": response(), "T"+str(NOW): response(NOW, "explicit")})
        st = s.recover(True, report=lambda _: None)
        self.assertFalse(st.pref_known)
        self.assertEqual(self.port.commands, ["STATUS", "T"+str(NOW)])

    def test_cli_explicit_port_and_consent(self):
        with contextlib.redirect_stderr(io.StringIO()):
            for argv in ([], ["--port", "AUTO"], ["--port", "COM4", "--restore-sleep", "off"],
                         ["--port", "COM4", "--watch-seconds", "3601"]):
                with self.assertRaises(SystemExit):
                    sync.parse_args(argv)


if __name__ == "__main__":
    unittest.main()
