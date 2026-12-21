#!/usr/bin/env python3
#
# Copyright (c) 2026 Nordic Semiconductor ASA
#
# SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
#
"""
Range a Matter device with the BLE adapter of this computer, optionally commissioning it first with chip-tool.

The script:
  1. optionally commissions the device over BLE with chip-tool (--commission thread, with the Thread active
     operational dataset as a hex string, or --commission wifi, the SSID and password are asked),
  2. makes the Bluetooth adapter of this computer a BLE Beacon of the Matter Proximity Ranging cluster
     (service UUID 0xFFF6, obfuscated BLE Device ID),
  3. sends the StartRangingRequest command to the device (BLE scanning role, the peer is this computer)
     and prints the RangingResult events reported by the device.

Without --commission the device must already be commissioned with the storage that chip-tool uses by default
(use --clean to remove that storage). The device measures the RSSI of the beacon without any BLE connection.

Requirements: chip-tool in PATH (or --chip-tool), BlueZ with the D-Bus python bindings (python3-dbus, python3-gi)
and a powered-on Bluetooth adapter.
"""

import argparse
import getpass
import glob
import hashlib
import hmac
import json
import os
import re
import secrets
import shlex
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time

CLUSTER_ID = 0x0433
CMD_START_RANGING = 0x00
CMD_STOP_RANGING = 0x02
EVENT_RANGING_RESULT = 0x0000
TECH_BLE_BEACON_RSSI = 3
ROLE_BLE_SCANNING = 2
SECURITY_MODE_OBFUSCATION = 0
MATTER_UUID16 = 0xFFF6
OPCODE_PROXIMITY_RANGING = 0x02

BOLD, DIM, GREEN, RED, YELLOW, RESET = "\033[1m", "\033[2m", "\033[32m", "\033[31m", "\033[33m", "\033[0m"
ANSI = re.compile(r"\x1b\[[0-9;]*m")
TOO_LINE = re.compile(r"\[TOO\]\s*(.*)")


def say(msg, color=""):
    print(f"{color}{msg}{RESET}" if color else msg, flush=True)


# --------------------------------------------------------------------------------------------------------------
# Beacon payload
# --------------------------------------------------------------------------------------------------------------

def obfuscated_id(device_id: int, key: bytes, counter: int) -> bytes:
    """HMAC-SHA256(key, BLEDeviceID || counter)[0..15], both big-endian (connectedhomeip SDK)."""
    return hmac.new(key, struct.pack(">QH", device_id, counter), hashlib.sha256).digest()[:16]


def beacon_payload(device_id: int, key: bytes, counter: int, tx_power: int) -> bytes:
    """Beacon service data (without the UUID) in the connectedhomeip SDK format, 21 bytes:
    OpCode | AdvVersion | counter (BE16) | Obfuscated BLEDeviceID (16) | TxPower."""
    return bytes([OPCODE_PROXIMITY_RANGING, 0]) + struct.pack(">H", counter) + \
        obfuscated_id(device_id, key, counter) + struct.pack("b", tx_power)


def self_test():
    got = beacon_payload(0x1122334455667788, bytes(range(16)), 7, -4)
    if len(got) != 21 or got[:4].hex() != "02000007" or got[-1:] != b"\xfc":
        raise SystemExit(f"Beacon payload self-test failed: {got.hex()}")


# --------------------------------------------------------------------------------------------------------------
# BlueZ advertiser (this computer is the BLE Beacon)
# --------------------------------------------------------------------------------------------------------------

class Beacon:
    """Advertises the Proximity Ranging beacon with BlueZ and increments the message counter periodically."""

    ADV_PATH = "/org/nordic/proximityranging/adv{}"

    def __init__(self, adapter, device_id, key, tx_power, interval_ms, rotate_s):
        import dbus
        import dbus.mainloop.glib
        import dbus.service
        from gi.repository import GLib

        self.dbus, self.GLib = dbus, GLib
        dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
        dbus.mainloop.glib.threads_init()
        self.bus = dbus.SystemBus()
        self.adapter_path = f"/org/bluez/{adapter}"
        self.device_id, self.key, self.tx_power = device_id, key, tx_power
        self.interval_ms, self.rotate_s = interval_ms, rotate_s
        self.counter = 0
        self.adv = None
        self.adv_path = None
        self.adv_index = 0

        try:
            obj = self.bus.get_object("org.bluez", self.adapter_path)
            self.props = dbus.Interface(obj, "org.freedesktop.DBus.Properties")
            self.manager = dbus.Interface(
                obj, "org.bluez.LEAdvertisingManager1")
            if not self.props.Get("org.bluez.Adapter1", "Powered"):
                self.props.Set("org.bluez.Adapter1",
                               "Powered", dbus.Boolean(True))
        except dbus.exceptions.DBusException as e:
            raise SystemExit(
                f"Bluetooth adapter {adapter} is not available: {e}")

        beacon = self

        class Advertisement(dbus.service.Object):
            def __init__(self, bus, path, with_interval):
                self.with_interval = with_interval
                super().__init__(bus, path)

            def properties(self):
                payload = beacon_payload(
                    beacon.device_id, beacon.key, beacon.counter, beacon.tx_power)
                uuid = f"{MATTER_UUID16:08x}-0000-1000-8000-00805f9b34fb"
                props = {
                    "Type": "broadcast",
                    "ServiceData": dbus.Dictionary({uuid: dbus.Array([dbus.Byte(b) for b in payload], signature="y")},
                                                   signature="sv"),
                }
                if self.with_interval:
                    props["MinInterval"] = dbus.UInt32(beacon.interval_ms)
                    props["MaxInterval"] = dbus.UInt32(beacon.interval_ms)
                return props

            @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="s", out_signature="a{sv}")
            def GetAll(self, interface):
                return self.properties()

            @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ss", out_signature="v")
            def Get(self, interface, name):
                return self.properties()[name]

            @dbus.service.method("org.bluez.LEAdvertisement1", in_signature="", out_signature="")
            def Release(self):
                pass

        self.Advertisement = Advertisement
        self.with_interval = True

    # All D-Bus activity runs in the GLib main loop thread with asynchronous calls: BlueZ calls back into the
    # advertisement object while RegisterAdvertisement is processed, so blocking the loop would deadlock.

    def _register(self, done=None):
        """Registers a new advertisement object (a new path each time), then unregisters the previous one."""
        previous = (self.adv, self.adv_path)
        self.adv_index += 1
        path = self.ADV_PATH.format(self.adv_index)
        adv = self.Advertisement(self.bus, path, self.with_interval)

        def ok():
            self.adv, self.adv_path = adv, path
            self._unregister(*previous)
            if done:
                done(None)

        def failed(error):
            adv.remove_from_connection()
            if self.with_interval and previous[0] is None:
                # The controller or BlueZ does not support the advertising interval, use the default one.
                self.with_interval = False
                self._register(done)
            elif done:
                done(error)
            else:
                say(f"Advertising update failed: {error}", YELLOW)

        self.manager.RegisterAdvertisement(
            path, {}, reply_handler=ok, error_handler=failed, timeout=10)

    def _unregister(self, adv, path):
        if adv is None:
            return
        self.manager.UnregisterAdvertisement(path, reply_handler=lambda: adv.remove_from_connection(),
                                             error_handler=lambda e: adv.remove_from_connection())

    def _rotate(self):
        """The counter is incremented regularly, as required by the specification (at least every 15 minutes)."""
        if self.counter >= 0xFFFF - 1:
            say("The BLERBCMessageCounter is exhausted, the ranging session ends.", YELLOW)
            return False
        self.counter += 1
        self._register()  # the beacon with the new counter starts before the previous one is removed
        return True

    def start(self):
        result = []
        started = threading.Event()

        def done(error):
            result.append(error)
            started.set()

        def setup():
            self._register(done)
            self.GLib.timeout_add_seconds(self.rotate_s, self._rotate)
            return False

        self.loop = self.GLib.MainLoop()
        self.GLib.idle_add(setup)
        threading.Thread(target=self.loop.run, daemon=True).start()
        if not started.wait(15) or result[0]:
            raise SystemExit(
                f"Cannot start advertising: {result[0] if started.is_set() else 'timeout'}")

    def stop(self):
        finished = threading.Event()

        def teardown():
            self.manager.UnregisterAdvertisement(self.adv_path, reply_handler=finished.set,
                                                 error_handler=lambda e: finished.set()) if self.adv else finished.set()
            return False

        self.GLib.idle_add(teardown)
        finished.wait(3)
        self.loop.quit()


# --------------------------------------------------------------------------------------------------------------
# chip-tool
# --------------------------------------------------------------------------------------------------------------

class ChipTool:
    def __init__(self, binary, ble_controller, dry_run):
        self.binary, self.ble_controller, self.dry_run = binary, ble_controller, dry_run
        self.named = False

    def command(self, args, secret_indexes=()):
        cmd = [self.binary] + [str(a) for a in args]
        shown = [("********" if i - 1 in secret_indexes else a)
                 for i, a in enumerate(cmd)]
        say("$ " + shlex.join(shown), DIM)
        return cmd

    def run(self, args, secret_indexes=(), show=lambda line: None):
        """Runs chip-tool, passes every output line to 'show' and returns (exit code, full output)."""
        if self.dry_run:
            self.command(args, secret_indexes)
            return 0, ""
        proc = subprocess.Popen(self.command(args, secret_indexes), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, errors="replace")
        output = []
        for line in proc.stdout:
            line = ANSI.sub("", line.rstrip("\n"))
            output.append(line)
            show(line)
        return proc.wait(), "\n".join(output)

    def pairing(self, kind, node_id, credentials, secret_indexes, pin, discriminator, setup_code):
        """kind: thread or wifi"""
        if setup_code:
            args = ["pairing", f"code-{kind}",
                    node_id] + credentials + [setup_code]
        else:
            args = ["pairing", f"ble-{kind}", node_id] + \
                credentials + [pin, discriminator]
        args += ["--bypass-attestation-verifier", "true",
                 "--ble-controller", self.ble_controller]
        return self.run(args, secret_indexes, show=show_pairing_progress)

    def detect_named_commands(self):
        """Checks whether this chip-tool knows the Proximity Ranging cluster by name (otherwise the raw 'any'
        commands with cluster, command and field IDs are used)."""
        try:
            result = subprocess.run([self.binary, "proximityranging"], capture_output=True, text=True, timeout=30)
            self.named = "start-ranging-request" in result.stdout + result.stderr
        except (OSError, subprocess.SubprocessError):
            self.named = False
        say("chip-tool knows the Proximity Ranging cluster, using the named commands." if self.named else
            "chip-tool does not know the Proximity Ranging cluster, using the raw commands (any command-by-id).", DIM)

    def start_ranging_args(self, node_id, endpoint, peer_id, key, duration, interval):
        if self.named:
            role = {"role": ROLE_BLE_SCANNING, "peerBLEDeviceID": peer_id,
                    "BLERBCSecurityMode": SECURITY_MODE_OBFUSCATION, "sessionKey": "hex:" + key.hex()}
            trigger = {"startTime": 0, "endTime": duration, "rangingInstanceInterval": interval}
            return ["proximityranging", "start-ranging-request", TECH_BLE_BEACON_RSSI, json.dumps(trigger), node_id,
                    endpoint, "--BLERangingDeviceRoleConfig", json.dumps(role)]
        return ["any", "command-by-id", hex(CLUSTER_ID), hex(CMD_START_RANGING),
                json.dumps(start_ranging_payload(peer_id, key, duration, interval)), node_id, endpoint]

    def stop_ranging_args(self, node_id, endpoint, session_id):
        if self.named:
            return ["proximityranging", "stop-ranging-request", session_id, node_id, endpoint]
        return ["any", "command-by-id", hex(CLUSTER_ID), hex(CMD_STOP_RANGING),
                json.dumps({"0": session_id}), node_id, endpoint]

    def events_args(self, node_id, endpoint):
        if self.named:
            return ["proximityranging", "subscribe-event", "ranging-result", 0, 10, node_id, endpoint]
        return ["any", "subscribe-event-by-id", hex(CLUSTER_ID), hex(EVENT_RANGING_RESULT), 0, 10, node_id, endpoint]

    def start_ranging(self, *params):
        return self.run(self.start_ranging_args(*params))

    def stop_ranging(self, *params):
        return self.run(self.stop_ranging_args(*params))

    def subscribe_events(self, node_id, endpoint):
        args = self.events_args(node_id, endpoint)
        if self.dry_run:
            self.command(args)
            return None
        return subprocess.Popen(self.command(args), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                errors="replace")


def show_pairing_progress(line):
    interesting = ("Device commissioning completed", "Commissioning stage", "Commissioning failed",
                   "Failed", "Error", "Discovered device", "PASE", "Connected")
    if any(word in line for word in interesting):
        match = TOO_LINE.search(line)
        say("  " + (match.group(1)
            if match else re.sub(r"^\[[^\]]*\]\s*(\[[^\]]*\]\s*)?", "", line)), DIM)


def find_chip_tool(explicit):
    binary = explicit or shutil.which("chip-tool")
    if not binary or not os.path.isfile(binary) or not os.access(binary, os.X_OK):
        raise SystemExit(
            "chip-tool not found in PATH. Provide its location with the --chip-tool argument.")
    return binary


def chip_tool_storage_files():
    """Files of the default chip-tool storage: the fabric of the commissioner (chip_tool_config*.ini)."""
    directory = os.environ.get("TMPDIR") or "/tmp"
    return sorted(glob.glob(os.path.join(directory, "chip_tool_config*.ini")))


def clean_storage(dry_run):
    files = chip_tool_storage_files()
    for path in files:
        say(f"{'[dry run] would remove' if dry_run else 'Removing'} {path}", DIM)
        if not dry_run:
            os.remove(path)
    if not files:
        say("chip-tool storage is already empty.", DIM)


# --------------------------------------------------------------------------------------------------------------
# User interaction
# --------------------------------------------------------------------------------------------------------------

def normalize_dataset(text):
    text = re.sub(r"^(hex:|0x)", "", re.sub(r"\s+", "", text), flags=re.I)
    if not (re.fullmatch(r"([0-9a-fA-F]{2})+", text) and len(text) // 2 <= 254):
        raise SystemExit(
            f"{RED}--dataset is not a valid hex string (even number of hex digits, up to 254 bytes).{RESET}")
    return text.lower()


def ask_wifi():
    try:
        ssid = input("Wi-Fi SSID: ").strip()
        password = getpass.getpass("Wi-Fi password (hidden): ")
    except EOFError:
        raise SystemExit(
            f"{RED}The Wi-Fi credentials are needed for --commission wifi.{RESET}")
    return ssid, password


# --------------------------------------------------------------------------------------------------------------
# Ranging
# --------------------------------------------------------------------------------------------------------------

def start_ranging_payload(peer_id, key, duration, interval):
    """StartRangingRequest fields in the chip-tool "any" JSON format (keys are field IDs)."""
    return {
        "0": TECH_BLE_BEACON_RSSI,
        "2": {  # BLERangingDeviceRoleConfig
            "0": ROLE_BLE_SCANNING,
            "1": f"u:{peer_id}",  # the beacon is this computer
            "2": SECURITY_MODE_OBFUSCATION,
            "3": "hex:" + key.hex(),
        },
        "6": {  # Trigger: start now, end after 'duration' seconds, measure every 'interval' seconds
            "0": 0,
            "1": duration,
            "2": interval,
        },
    }


def parse_session_id(output):
    match = re.search(r"Command Response Data.*?0x0\s*=\s*(\d+)", output, re.S) or \
        re.search(r"SessionID[^0-9]*(\d+)", output) or re.search(
            r"\b0x0\s*=\s*(\d+)\s*\(unsigned\)", output)
    return int(match.group(1)) if match else None


def command_failed(output):
    return "Run command failure" in output or re.search(r"Status[ =:]+0x(?!0+\b)[0-9a-fA-F]+", output) is not None


def print_events(proc):
    """Summarizes the RangingResult events received through the subscription.

    chip-tool has no built-in decoder for the Proximity Ranging cluster, so only the event
    number and timestamp are available here; the measured values are logged by the device.
    """
    number = None
    for line in proc.stdout:
        line = ANSI.sub("", line.rstrip("\n"))
        match = re.search(r"Event number:\s*(\d+)", line)
        if match:
            number = match.group(1)
            continue
        match = re.search(r"Timestamp:\s*(\d+)", line)
        if match and number is not None:
            say(f"  RangingResult event #{number} (device time {match.group(1)} ms)", GREEN)
            number = None
            continue
        match = TOO_LINE.search(line)
        if match and match.group(1).strip() and not re.match(
                r"(Don't know how to log|Endpoint:|Priority:|Sending |cluster )", match.group(1).strip()):
            say("  " + match.group(1), DIM)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument(
        "--chip-tool", help="path to chip-tool, needed only if it is not in PATH")
    parser.add_argument("--clean", action="store_true",
                        help="remove the default chip-tool storage (its fabric) before doing anything else")
    parser.add_argument("--commission", choices=["thread", "wifi"],
                        help="commission the device first, over Thread (needs --dataset) or Wi-Fi (the SSID and "
                             "password are asked); without it the device is treated as already commissioned")
    parser.add_argument(
        "--dataset", help="Thread active operational dataset as a hex string (--commission thread)")
    parser.add_argument(
        "--discriminator", help="setup discriminator of the device (--commission)")
    parser.add_argument("--setup-code", help="QR code (MT:...) or manual pairing code (--commission), "
                                             "instead of --discriminator and --pin")
    parser.add_argument("--pin", default="20202021",
                        help="setup PIN code (--commission, default: %(default)s)")
    parser.add_argument("--node-id", default="1",
                        help="node ID of the device (default: %(default)s)")
    parser.add_argument("--endpoint", default="2",
                        help="endpoint with the Proximity Ranging cluster (default: %(default)s)")
    parser.add_argument("--adapter", default="hci0",
                        help="Bluetooth adapter used as the beacon and by chip-tool")
    parser.add_argument("--tx-power", type=int, default=0,
                        help="Tx power in dBm written to the beacon (default: 0)")
    parser.add_argument("--adv-interval", type=int, default=100,
                        help="advertising interval in ms (default: 100)")
    parser.add_argument("--rotate", type=int, default=10,
                        help="seconds between message counter increments")
    parser.add_argument("--duration", type=int, default=3600,
                        help="ranging session length in seconds")
    parser.add_argument("--interval", type=int, default=2,
                        help="seconds between ranging instances")
    parser.add_argument("--beacon-only", action="store_true",
                        help="only advertise the beacon and print the StartRangingRequest to use it manually")
    parser.add_argument("--dry-run", action="store_true",
                        help="print the chip-tool commands without running them")
    args = parser.parse_args()

    if args.commission:
        if args.beacon_only:
            parser.error("--beacon-only does not commission the device")
        if not args.discriminator and not args.setup_code:
            parser.error("--commission needs --discriminator or --setup-code")
        if args.commission == "thread" and not args.dataset:
            parser.error("--commission thread needs --dataset")
        if args.commission == "wifi" and args.dataset:
            parser.error("--dataset is used only with --commission thread")
    else:
        for name in ("dataset", "discriminator", "setup_code"):
            if getattr(args, name):
                parser.error(
                    f"--{name.replace('_', '-')} is used only with --commission")
        if args.clean:
            parser.error(
                "--clean removes the fabric, the device has to be commissioned again: add --commission")

    self_test()
    chip_tool = find_chip_tool(args.chip_tool)
    ble_index = re.sub(r"\D", "", args.adapter) or "0"
    tool = ChipTool(chip_tool, ble_index, args.dry_run)
    tool.detect_named_commands()

    if args.clean:
        clean_storage(args.dry_run)

    peer_id = secrets.randbits(64) or 1
    key = secrets.token_bytes(16)
    start_params = (args.node_id, args.endpoint, peer_id, key, args.duration, args.interval)

    if args.beacon_only:
        say(f"Beacon of BLE Device ID 0x{peer_id:016x}, session key {key.hex()}")
        say("StartRangingRequest to use with this beacon:")
        say("  chip-tool " + shlex.join(str(a) for a in tool.start_ranging_args(*start_params)))
    else:
        # 1. Commissioning
        if args.commission:
            if args.commission == "thread":
                creds, secrets_idx = [
                    f"hex:{normalize_dataset(args.dataset)}"], (3,)
            else:
                ssid, password = ask_wifi()
                creds, secrets_idx = [ssid, password], (4,)
            say(f"\n{BOLD}Commissioning node {args.node_id} over BLE...{RESET}")
            rc, out = tool.pairing(args.commission, args.node_id, creds, secrets_idx, args.pin,
                                   args.discriminator, args.setup_code)
            if rc != 0 or ("Device commissioning completed with success" not in out and not args.dry_run):
                raise SystemExit(
                    f"{RED}Commissioning failed (chip-tool exit code {rc}).{RESET}")
            say("Commissioning completed.", GREEN)

    # 2. This computer is the BLE beacon
    if args.dry_run and not args.beacon_only:
        beacon = None
        say(f"[dry run] the beacon of 0x{peer_id:016x} would be advertised on {args.adapter}", DIM)
    else:
        beacon = Beacon(args.adapter, peer_id, key, args.tx_power,
                        args.adv_interval, args.rotate)
        beacon.start()
        say(f"\n{BOLD}Advertising the beacon on {args.adapter}{RESET} (BLE Device ID 0x{peer_id:016x}, "
            f"counter incremented every {args.rotate} s)", GREEN)

    stop = threading.Event()
    signal.signal(signal.SIGINT, lambda *_: stop.set())
    signal.signal(signal.SIGTERM, lambda *_: stop.set())

    session_id = None
    events = None
    try:
        if not args.beacon_only:
            # 3. Start the ranging session and watch the results
            say(f"\n{BOLD}Starting the ranging session (node {args.node_id}, endpoint {args.endpoint})...{RESET}")
            rc, out = tool.start_ranging(*start_params)
            if not args.dry_run:
                if rc != 0 or command_failed(out):
                    say(out[-1500:], DIM)
                    raise SystemExit(
                        f"{RED}StartRangingRequest failed.{RESET}")
                session_id = parse_session_id(out)
                say(f"Ranging session started (SessionID {session_id if session_id is not None else 'unknown'}).",
                    GREEN)
            events = tool.subscribe_events(args.node_id, args.endpoint)
            if events:
                say("Ranging results (Ctrl+C to stop):", BOLD)
                threading.Thread(target=print_events, args=(
                    events,), daemon=True).start()
        else:
            say("\nBeacon running, Ctrl+C to stop.", BOLD)

        while not stop.is_set() and not args.dry_run:
            time.sleep(0.5)
    finally:
        say("\nStopping...", DIM)
        if events:
            events.terminate()
        if session_id is not None:
            tool.stop_ranging(args.node_id, args.endpoint, session_id)
        if beacon:
            beacon.stop()


if __name__ == "__main__":
    main()
