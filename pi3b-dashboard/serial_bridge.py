import threading
import json
import serial


class DisplayBridge:
    def __init__(self, port, baud=115200, timeout=2):
        self.port = port
        self.baud = baud
        self.timeout = timeout
        self._ser = None
        self._lock = threading.Lock()

    def connect(self):
        self._ser = serial.Serial(self.port, self.baud, timeout=self.timeout)

    def disconnect(self):
        if self._ser and self._ser.is_open:
            self._ser.close()
        self._ser = None

    @property
    def connected(self):
        return self._ser is not None and self._ser.is_open

    def _send(self, message):
        with self._lock:
            self._ser.write((message + "\n").encode())
            self._ser.flush()
            line = self._ser.readline().decode().strip()
            return line

    def ping(self):
        resp = self._send("PING")
        return resp == "PONG"

    def query_state(self):
        resp = self._send("QUERY")
        if resp.startswith("STATE|"):
            return json.loads(resp[6:])
        return None

    def timer_start(self, group="*"):
        return self._send(f"TSTART|{group}")

    def timer_stop(self, group="*"):
        return self._send(f"TSTOP|{group}")

    def timer_reset(self, group="*"):
        return self._send(f"TRESET|{group}")

    def timer_set(self, group, seconds):
        return self._send(f"TSET|{group}|{seconds}")

    def mark_set(self, group, value):
        return self._send(f"MSET|{group}|{value}")

    def mark_interval(self, group, ms):
        return self._send(f"MINT|{group}|{ms}")

    def mark_start(self, group="*"):
        return self._send(f"MSTART|{group}")

    def mark_stop(self, group="*"):
        return self._send(f"MSTOP|{group}")

    def mark_reset(self, group, value):
        return self._send(f"MRESET|{group}|{value}")

    def set_title(self, text):
        return self._send(f"TITLE|{text}")

    def set_brightness(self, value):
        return self._send(f"BRIGHT|{value}")

    def clear(self):
        return self._send("CLEAR")
