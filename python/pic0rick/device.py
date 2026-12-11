# Main libs
import os
import re
import sys
import glob
import time
import struct
import zlib
# Third party
import serial
import numpy as np


def _find_port():
    if sys.platform.startswith("win"):
        ports = glob.glob("COM[0-9]*")
    elif sys.platform.startswith("linux"):
        ports = glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*")
    elif sys.platform.startswith("darwin"):  # macOS
        ports = glob.glob("/dev/tty.usbmodem*") + glob.glob("/dev/tty.usbserial*")
    else:
        raise OSError(f"Unsupported platform: {sys.platform}")

    if not ports:
        raise OSError("No serial device found")
    return ports[0]


def pprint(ans):
    return "".join(b.decode("utf-8") for b in ans)


class Pic0rick:

    def sread(self):
        done = False
        ans = []
        while not done:
            res = self.ser.readline()
            ans.append(res)
            if res == b"":
                done = True
        if self.verbose:
            pprint(ans)
        if self.log:
            with open(self.log_file, "a") as f:
                for line in ans:
                    if line and line != b"":
                        f.write(line.decode("utf-8", errors="replace"))
        return ans

    def __init__(self, port=None, verbose=True, logging=False, log_file=".log"):
        self.verbose = verbose
        self.log = logging
        self.log_file = log_file

        # Detect the port
        port_device = port if port is not None else _find_port()
        print("Device on", port_device)

        self.ser = serial.Serial(port_device, 115200, timeout=0.2)
        self.ser.baudrate = 115200
        time.sleep(1)  # wait for the serial connection to initialize
        # Firmware >= 0.1.12 prints "pic0rick firmware vX uid: <id>" on connect.
        banner = pprint(self.sread())
        m = re.search(r"uid:\s*([0-9A-Fa-f]+)", banner)
        self.uid = m.group(1) if m else None

        self.Fech = 60e6  # ADC sampling frequency (Hz)

        # Which firmware flavour is running: the DSP build (-DDSP) answers
        # `status`; the default stdio build (rp2040.uf2 / rp2350.uf2) does not.
        # The high-level helpers below (set_gain, configure_pulse, arm_pulser,
        # read_raw, ...) work on both, picking the right CLI.
        self.is_dsp = self._detect_dsp()
        self._pulse = (200, 2000, 200)  # stdio: (negative, damp, positive) ns
        self._armed = False
        self.last_reply = ""
        print("Firmware flavour:", "DSP" if self.is_dsp else "stdio")
        if self.uid is None:  # banner already consumed by an earlier session
            self.uid = self.version().get("uid")
        print("Board UID:", self.uid or "unknown (firmware < 0.1.12)")

    def _detect_dsp(self):
        # A freshly enumerated port may already hold a partial junk line on the
        # device (e.g. host modem probing); terminate and discard it first.
        self.ser.write(b"\n")
        self.sread()
        self.ser.reset_input_buffer()
        self.ser.write(b"status\n")
        text = pprint(self.sread())
        return "Unknown command" not in text and "status" in text.lower()


    def dac(self, N):
        """Write a value to the 10-bit DAC MCP4812 (write dac).

        Args:
            N: DAC value (10-bit).
        """
        self.ser.write(bytearray("write dac " + str(N) + "\n", "ascii"))
        ans = self.sread()
        return ans
    
    def read(self):
        self.ser.write(bytearray("read\n", "ascii"))
        ans = self.sread()
        return ans

    def version(self):
        """Query the firmware `version` command and parse its report.

        Returns a dict with whatever the firmware reported. Keys (all optional,
        present only if the firmware emits the corresponding line):
            version : firmware version string, e.g. "0.1.1"
            uid     : Pico unique board ID, 16 hex chars (fw >= 0.1.12)
            changes : one-line change summary
            board   : PICO_BOARD, e.g. "pico2"
            chip    : e.g. "RP2350"
            mux     : raw mux line, e.g. "enabled (MAX14866)"
            mux_enabled : bool derived from `mux`
            build   : git build hash, e.g. "b0d9435" or "b0d9435-dirty"
            release : GitHub release URL for this version
            raw     : the full decoded response text
        """
        self.ser.write(bytearray("version\n", "ascii"))
        text = pprint(self.sread())
        info = {"raw": text}

        m = re.search(r"firmware\s+v(\d+\.\d+\.\d+)", text)
        if m:
            info["version"] = m.group(1)

        for line in text.splitlines():
            line = line.strip()
            if line.startswith("uid:"):
                info["uid"] = line.split(":", 1)[1].strip()
            elif line.startswith("changes:"):
                info["changes"] = line.split(":", 1)[1].strip()
            elif line.startswith("board:"):
                rest = line.split(":", 1)[1].strip()
                bm = re.match(r"(\S+)(?:\s*\(([^)]*)\))?", rest)
                if bm:
                    info["board"] = bm.group(1)
                    if bm.group(2):
                        info["chip"] = bm.group(2)
            elif line.startswith("mux:"):
                mux = line.split(":", 1)[1].strip()
                info["mux"] = mux
                info["mux_enabled"] = mux.lower().startswith("enabled")
            elif line.startswith("build:"):
                info["build"] = line.split(":", 1)[1].strip()
            elif line.startswith("release:"):
                info["release"] = line.split(":", 1)[1].strip()

        return info
    
    def pulse_adc_trigger(self, pon: int=200,poff:int=200,damp:int=2000):
        self.ser.write(bytearray("start acq "+str(pon)+" "+str(poff)+" "+str(damp)+"\n",'ascii'))
        ans = self.sread()
        return ans

    def write_mux(self, *values):
        """Load the MAX14866 mux shift register(s) (write mux).

        Firmware parses each argument as hexadecimal, so an int is sent as an
        uppercase hex string. A string is passed through verbatim, allowing an
        explicit "0x" prefix if desired.

        Several values drive a daisy chain of MAX14866 (DOUT -> DIN): one value
        per device, device 0 (the one wired to the Pico) first; all are shifted
        in and latched with a single LE pulse. More than one value needs the
        DSP firmware >= 0.1.13 (the stdio build takes exactly one).

        Args:
            *values: mux pattern(s) as ints, or hex strings (e.g. 0xFFFF or "FFFF").
        """
        if not values:
            raise ValueError("write_mux needs at least one value")
        args = [format(v, "X") if isinstance(v, int) else str(v) for v in values]
        self.ser.write(bytearray("write mux " + " ".join(args) + "\n", "ascii"))
        ans = self.sread()
        return ans

    def set_mux(self):
        """Pulse the MAX14866 SET line, enabling all switches (set mux)."""
        self.ser.write(bytearray("set mux\n", "ascii"))
        ans = self.sread()
        return ans

    def clear_mux(self):
        """Pulse the MAX14866 CLR line, disabling all switches (clear mux)."""
        self.ser.write(bytearray("clear mux\n", "ascii"))
        ans = self.sread()
        return ans

    # ------------------------------------------------------------------
    # DSP-build (-DDSP, RP2350) helpers. These speak the binary framed
    # protocol; use them only against a DSP firmware build (see status()).
    # ------------------------------------------------------------------

    def status(self):
        """Query the DSP-build `status` line and return it parsed (dict).

        Raises ValueError against a non-DSP firmware (no status line).
        """
        from pic0rick import dsp
        self.ser.reset_input_buffer()
        self.ser.write(b"status\n")
        line = self.ser.readline().decode("utf-8", "replace")
        info = dsp.parse_status(line)
        info["raw"] = line.strip()  # the Pico's exact status text
        return info

    def capture(self, payload="envelope"):
        """Trigger a one-shot DSP capture and return the parsed `dsp.Frame`.

        Args:
            payload: 'raw' (read_raw, 8000 samples), 'envelope' (read_fft, 4096)
                     or 'alaw' (4096). DSP firmware only.
        """
        from pic0rick import dsp
        command = {"raw": "read_raw", "envelope": "read_fft",
                   "alaw": "acq alaw"}.get(payload)
        if command is None:
            raise ValueError("payload must be raw, envelope or alaw")
        self.ser.reset_input_buffer()
        self.ser.write((command + "\n").encode("ascii"))
        # The firmware sends an "OK capture started ..." text line before the
        # binary frame; capture it (self.last_reply) so callers can display it.
        self.last_reply = self.ser.readline().decode("utf-8", "replace").strip()
        return dsp.FrameReader(self.ser).read_frame()

    def read_fft(self):
        """One-shot 4096-sample Hilbert-envelope capture (DSP firmware)."""
        return self.capture("envelope")

    def read_raw(self):
        """One-shot 8000-sample raw ADC capture as a `dsp.Frame`.

        Works on both builds (stdio: `start acq` + `read`).
        """
        if not self.is_dsp:
            return self._stdio_read_raw()
        return self.capture("raw")

    def set_gain(self, value):
        """Set the TGC gain DAC, 0..1023.

        DSP build: `dac write <n>`; stdio build: `write dac <n>`.
        """
        if not self.is_dsp:
            return self.dac(int(value))
        self.ser.write(("dac write %d\n" % int(value)).encode("ascii"))
        return self.sread()

    def configure_pulse(self, negative_ns, damp_ns, positive_ns,
                        order="pos-first"):
        """Configure the pulser.

        DSP build: `pulse config ...`. The stdio build has no separate config
        command, so the timings are stored and sent with the next `start acq`
        (stdio is always positive-first).
        """
        if not self.is_dsp:
            if order != "pos-first":
                raise ValueError("stdio firmware only supports order='pos-first'")
            self._pulse = (int(negative_ns), int(damp_ns), int(positive_ns))
            return []
        self.ser.write(
            ("pulse config %d %d %d %s\n"
             % (int(negative_ns), int(damp_ns), int(positive_ns), order))
            .encode("ascii"))
        return self.sread()

    def arm_pulser(self):
        """Arm the pulser so the next capture transmits."""
        self._armed = True
        if not self.is_dsp:
            return []  # stdio `start acq` arms + disarms around each capture
        self.ser.write(b"pulser arm\n")
        return self.sread()

    def disarm_pulser(self):
        """Disarm the pulser."""
        self._armed = False
        if not self.is_dsp:
            return []
        self.ser.write(b"pulser disarm\n")
        return self.sread()

    # ------------------------------------------------------------------
    # Mux-sequence streaming (DSP firmware >= 0.1.13, MUX build).
    # ------------------------------------------------------------------

    def _dsp_ok(self, command):
        """Send one DSP-build text command; return its reply line, or raise
        RuntimeError if the firmware answered anything but ``OK ...``."""
        self.ser.reset_input_buffer()
        self.ser.write((command + "\n").encode("ascii"))
        reply = self.ser.readline().decode("utf-8", "replace").strip()
        self.last_reply = reply
        if not reply.startswith("OK"):
            raise RuntimeError("%r failed: %s" % (command, reply or "no reply"))
        return reply

    @staticmethod
    def _parse_ints(reply):
        """``OK key=1 key2=2 ...`` -> {"key": 1, "key2": 2} (int fields only)."""
        return {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)\b", reply)}

    def mux_seq_info(self):
        """Stored mux sequence: dict with chain, steps, max_chain, max_steps."""
        return self._parse_ints(self._dsp_ok("mux seq"))

    def mux_seq_get(self, step):
        """The words (one per device, device 0 first) of a stored step."""
        reply = self._dsp_ok("mux seq get %d" % int(step))
        words = reply.split("words=", 1)[1]
        return [int(w, 16) for w in words.split()]

    def load_mux_sequence(self, steps):
        """Upload a mux scan sequence for ``start_stream(..., mux=True)``.

        Args:
            steps: list of steps. Each step is a list with one 16-bit word per
                MAX14866 in the daisy chain, device 0 (wired to the Pico) first;
                a bare int is a one-device step. All steps must have the same
                length, which becomes the firmware's ``mux chain``.

        Replaces whatever sequence the firmware held. Returns ``mux_seq_info()``.
        During the stream, ``frame.header.mux_step`` is the index into
        ``steps`` of the words latched for that frame.
        """
        from pic0rick import dsp
        rows = [[s] if isinstance(s, int) else [int(w) for w in s]
                for s in steps]
        if not rows:
            raise ValueError("empty mux sequence")
        chain = len(rows[0])
        if any(len(r) != chain for r in rows):
            raise ValueError("every step needs one word per device "
                             "(all steps the same length)")
        if not 1 <= chain <= dsp.MUX_MAX_CHAIN:
            raise ValueError("chain must be 1..%d devices" % dsp.MUX_MAX_CHAIN)
        if len(rows) > dsp.MUX_MAX_STEPS:
            raise ValueError("at most %d steps" % dsp.MUX_MAX_STEPS)
        if any(not 0 <= w <= 0xFFFF for r in rows for w in r):
            raise ValueError("mux words are 16-bit (0..0xFFFF)")
        self._dsp_ok("mux chain %d" % chain)
        self._dsp_ok("mux seq clear")
        for r in rows:
            self._dsp_ok("mux seq add " + " ".join("%04X" % w for w in r))
        return self.mux_seq_info()

    def start_stream(self, payload="envelope", rate_hz=10, mux=False):
        """Start a DSP-build stream; read it with read_stream_frame().

        Args:
            payload: 'raw', 'envelope' or 'alaw'.
            rate_hz: frames per second (firmware limits: raw 100, envelope 50,
                     alaw 70).
            mux: walk the sequence loaded with load_mux_sequence(): step i is
                 latched before capture i, and each frame's
                 ``header.mux_step`` says which step it was captured on. With K
                 steps every step comes round at rate_hz / K.

        Returns the firmware's ``OK stream started ...`` line. End the stream
        with stop_stream(): the firmware ignores every other command while a
        stream runs.
        """
        from pic0rick import dsp
        command = "stream start %s %d" % (payload, int(rate_hz))
        if mux:
            command += " mux"
        reply = self._dsp_ok(command)
        self._stream_reader = dsp.FrameReader(self.ser)
        return reply

    def read_stream_frame(self):
        """Next `dsp.Frame` of the stream started with start_stream()."""
        reader = getattr(self, "_stream_reader", None)
        if reader is None:
            raise RuntimeError("no stream running (call start_stream first)")
        return reader.read_frame()

    def stop_stream(self, timeout=5.0):
        """Stop the stream; skip the frames still in flight and return the
        ``OK stream stopped drops=N`` line."""
        reader = getattr(self, "_stream_reader", None)
        self._stream_reader = None
        buf = bytearray(reader.buffer) if reader is not None else bytearray()
        self.ser.write(b"stream stop\n")
        pattern = re.compile(rb"(OK stream (?:already )?stopped[^\r\n]*)\r?\n")
        deadline = time.time() + timeout
        while True:
            m = pattern.search(buf)
            if m:
                self.last_reply = m.group(1).decode("utf-8", "replace")
                return self.last_reply
            if time.time() > deadline:
                raise TimeoutError("no 'OK stream stopped' reply")
            del buf[:-256]  # the reply line is short: keep only the tail
            buf.extend(self.ser.read(4096))

    def _stdio_read_raw(self):
        """stdio build: `start acq` + `read`, wrapped as a raw `dsp.Frame`."""
        from pic0rick import dsp
        negative_ns, damp_ns, positive_ns = self._pulse
        self.ser.reset_input_buffer()
        self.ser.write(("start acq %d %d %d\n"
                        % (positive_ns, negative_ns, damp_ns)).encode("ascii"))
        text = pprint(self.sread())
        if "Acquisition ended" not in text:
            raise RuntimeError("acquisition failed: " + text.strip())
        self.last_reply = "Acquisition ended"

        self.ser.write(b"read\n")
        lines, deadline = [], time.time() + 5
        while time.time() < deadline:
            line = self.ser.readline().decode("utf-8", "replace")
            if "End of ACQ" in line:
                break
            lines.append(line)
        else:
            raise TimeoutError("no end-of-acquisition marker from `read`")
        data = "".join(lines).split("Start of ACQ")[-1].strip("-\r\n ")
        samples = np.array([int(x, 16) for x in data.split(",") if x.strip()],
                           dtype="<u2")
        payload = samples.tobytes()
        header = dsp.FrameHeader(
            version=dsp.PROTOCOL_VERSION, payload_type=1, flags=0, sequence=0,
            sample_count=len(samples), sample_rate_hz=int(self.Fech),
            payload_bytes=len(payload), capture_timestamp_us=0,
            adc_dc_mean=float(samples.mean()) if len(samples) else 0.0,
            envelope_peak=0.0, alaw_reference=0.0, negative_ns=negative_ns,
            damp_ns=damp_ns, positive_ns=positive_ns, dropped_frames=0,
            payload_crc32=zlib.crc32(payload))
        return dsp.Frame(header=header, payload=payload)
