# 3DArtmaker Heatmap Renkforce: liest die Z-Kompensationsmatrix der Marlin-RFxxxx-Firmware (M3013 P1, Format
# wie RF Repetier) und zeigt sie als Heatmap und 3D-Ansicht. Matrix 1..9 im EEPROM waehlbar (M3009).
import re
import threading
import time

import flask
import octoprint.plugin
from octoprint.access.permissions import Permissions

__plugin_version__ = "1.1.0"

CAPTURE_TIMEOUT = 30.0
NUM_RE = re.compile(r"^-?\d+(?:\.\d+)?$")
MM_RE = re.compile(r"\(= (-?\d+(?:\.\d+)?) \[mm\]\)")
END_RE = re.compile(r"(?:g_nActiveHeatBed|aktive Heizbett-Matrix) = (\d+), Kompensation (\d)")
ACTIVE_RE = re.compile(r"M3009: aktive Heizbett-Matrix: (\d+)")
MS_RE = re.compile(r"Z-Mikroschritte der Matrix = (-?\d+) \(jetzt (\d+)\)")
ERRORS = ("ist leer oder ungueltig", "keine Z-Matrix", "ungueltige Matrix", "nicht waehrend eines Drucks")


class ArtmakerHeatmapPlugin(octoprint.plugin.AssetPlugin,
                      octoprint.plugin.TemplatePlugin,
                      octoprint.plugin.SimpleApiPlugin):

    def initialize(self):
        self._lock = threading.Lock()
        self._cap = None
        self._started = 0.0

    def get_assets(self):
        return {"js": ["js/artmaker_heatmap_renkforce.js"], "css": ["css/artmaker_heatmap_renkforce.css"]}

    def get_template_configs(self):
        return [{"type": "tab", "name": "3DArtmaker Heatmap", "custom_bindings": True}]

    def is_template_autoescaped(self):
        return True

    # ------------------------------------------------------------------ API
    def get_api_commands(self):
        return {"read": [], "select": ["slot"]}

    def is_api_protected(self):
        return True

    def on_api_command(self, command, data):
        if not Permissions.CONTROL.can():
            return flask.abort(403)
        if not self._printer.is_operational():
            return flask.jsonify(ok=False, error="Der Drucker ist nicht verbunden.")
        try:
            slot = int(data.get("slot") or 0)
        except (TypeError, ValueError):
            slot = -1
        if not 0 <= slot <= 9:
            return flask.jsonify(ok=False, error="Matrix 1 bis 9.")
        if command == "read":
            self._start(slot)
            self._printer.commands("M3013 S%d P1" % slot if slot else "M3013 P1")
            return flask.jsonify(ok=True)
        if command == "select":
            if not slot:
                return flask.jsonify(ok=False, error="Matrix 1 bis 9.")
            if self._printer.is_printing() or self._printer.is_paused():
                return flask.jsonify(ok=False, error="Nicht während eines Drucks.")
            self._start(slot)
            self._printer.commands(["M3009 S%d" % slot, "M3013 P1"])
            return flask.jsonify(ok=True)
        return flask.abort(400)

    def _start(self, slot):
        with self._lock:
            self._cap = {"slot": slot, "rows": [], "in": False}
            self._started = time.time()

    # ------------------------------------------------------------------ Antworten der Firmware
    def on_gcode_received(self, comm, line, *args, **kwargs):
        if self._cap is None:
            return line
        try:
            self._parse(line)
        except Exception:
            self._logger.exception("Zeile nicht lesbar: %r", line)
        return line

    def _parse(self, line):
        s = line.strip()
        while s.startswith("echo:"):
            s = s[5:].strip()
        with self._lock:
            c = self._cap
            if c is None:
                return
            if time.time() - self._started > CAPTURE_TIMEOUT:
                self._cap = None
                self._send({"type": "error", "msg": "Keine Antwort auf M3013."})
                return
            m = ACTIVE_RE.search(s)
            if m:
                c["active"] = int(m.group(1))
                return
            if any(e in s for e in ERRORS):
                self._cap = None
                self._send({"type": "error", "msg": s, "slot": c["slot"]})
                return
            if s.startswith("front left"):
                c["in"], c["rows"] = True, []
                return
            if c["in"] and s.startswith(";"):
                cells = [x.strip() for x in s.split(";")[1:] if x.strip()]
                if cells and all(NUM_RE.match(x) for x in cells):
                    c["rows"].append([float(x) for x in cells])
                return
            if s.startswith("offset ="):
                m = MM_RE.search(s)
                c["offset"] = float(m.group(1)) if m else None
                return
            if s.startswith("warpage ="):
                m = MM_RE.search(s)
                c["warpage"] = float(m.group(1)) if m else None
                return
            m = MS_RE.search(s)
            if m:
                c["ms"], c["ms_now"] = int(m.group(1)), int(m.group(2))
                return
            m = END_RE.search(s)
            if m and c["in"]:
                rows = c["rows"]
                self._cap = None
                if len(rows) < 3 or len(rows[0]) < 3:
                    self._send({"type": "error", "msg": "Matrix unvollständig.", "slot": c["slot"]})
                    return
                self._send({
                    "type": "matrix",
                    "slot": c["slot"],
                    "xs": rows[0][1:],                       # X-Positionen (mm)
                    "ys": [r[0] for r in rows[1:]],          # Y-Positionen (mm), vorne zuerst
                    "z": [r[1:] for r in rows[1:]],          # Werte (mm)
                    "offset": c.get("offset"),
                    "warpage": c.get("warpage"),
                    "ms": c.get("ms"), "ms_now": c.get("ms_now"),
                    "active": int(m.group(1)),
                    "comp": m.group(2) == "1",
                })

    def _send(self, payload):
        self._plugin_manager.send_plugin_message(self._identifier, payload)


__plugin_name__ = "3DArtmaker Heatmap Renkforce"
__plugin_description__ = ("Zeigt die Z-Kompensationsmatrix der Marlin-RFxxxx-Firmware (M3013) als Heatmap "
                          "und 3D-Ansicht, Matrix 1 bis 9 wählbar")
__plugin_author__ = "Dennis Rupprecht"
__plugin_url__ = "https://github.com/Dennis02121978/Marlin-RFxxxx"
__plugin_license__ = "GPLv3"
__plugin_pythoncompat__ = ">=3.7,<4"


def __plugin_load__():
    global __plugin_implementation__, __plugin_hooks__
    __plugin_implementation__ = ArtmakerHeatmapPlugin()
    __plugin_hooks__ = {
        "octoprint.comm.protocol.gcode.received": __plugin_implementation__.on_gcode_received,
    }
