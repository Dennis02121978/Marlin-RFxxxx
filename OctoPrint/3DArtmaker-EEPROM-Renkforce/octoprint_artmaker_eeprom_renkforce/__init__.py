# 3DArtmaker EEPROM Renkforce: zeigt und aendert die Renkforce-Einstellungen der Marlin-RFxxxx-Firmware
# (Filament/Duese, Hotend-Typ, Sense Offset, Flusskompensation, Notfall-Pause, ...).
# Liest die Zeilen aus M503, die der Marlin EEPROM Editor nicht kennt, und schreibt sie mit M500.
import re
import threading
import time

import flask
import octoprint.plugin
from octoprint.access.permissions import Permissions

__plugin_version__ = "1.1.1"

# Befehle, die das Plugin schreiben darf (alle landen mit M500 im EEPROM)
ALLOWED = ("M3931", "M3930", "M3909", "M3911", "M3075", "M3076", "M3050", "M3920",
           "M3105", "M3924", "M906")
# Befehle, die das Plugin aus M503 liest (M350 nur zur Anzeige)
WATCH = set(ALLOWED) | {"M350"}
PER_TOOL = ("M3930", "M3931", "M906")

LINE_RE = re.compile(r"^(M\d+)((?:\s+[A-Z]-?\d+(?:\.\d+)?)*)\s*(?:;.*)?$")
PARAM_RE = re.compile(r"([A-Z])(-?\d+(?:\.\d+)?)")
SAFE_RE = re.compile(r"^M\d+(?: [A-Z]-?\d+(?:\.\d+)?)*$")
CAPTURE_TIMEOUT = 30.0


class ArtmakerEEPROMPlugin(octoprint.plugin.AssetPlugin,
                       octoprint.plugin.TemplatePlugin,
                       octoprint.plugin.SimpleApiPlugin):

    def initialize(self):
        self._lock = threading.Lock()
        self._capture = None
        self._started = 0.0

    # ------------------------------------------------------------------ Oberflaeche
    def get_assets(self):
        return {"js": ["js/artmaker_eeprom_renkforce.js"], "css": ["css/artmaker_eeprom_renkforce.css"]}

    def get_template_configs(self):
        return [{"type": "tab", "name": "3DArtmaker EEPROM", "custom_bindings": True}]

    def is_template_autoescaped(self):
        return True

    # ------------------------------------------------------------------ API
    def get_api_commands(self):
        return {"read": [], "save": ["commands"]}

    def is_api_protected(self):
        return True

    def on_api_command(self, command, data):
        if not Permissions.CONTROL.can():
            return flask.abort(403)
        if not self._printer.is_operational():
            return flask.jsonify(ok=False, error="Der Drucker ist nicht verbunden.")
        if command == "read":
            self._start()
            self._printer.commands("M503")
            return flask.jsonify(ok=True)
        if command == "save":
            if self._printer.is_printing() or self._printer.is_paused():
                return flask.jsonify(ok=False, error="Nicht während eines Drucks.")
            cmds = [str(c).strip().upper() for c in data.get("commands") or []]
            bad = [c for c in cmds if not SAFE_RE.match(c) or c.split()[0] not in ALLOWED]
            if not cmds or bad:
                return flask.jsonify(ok=False, error="Ungültige Befehle: " + ", ".join(bad or ["keine"]))
            self._logger.info("Speichere: %s", "; ".join(cmds))
            self._start()
            self._printer.commands(cmds + ["M500", "M503"])
            return flask.jsonify(ok=True, commands=cmds)
        return flask.abort(400)

    def _start(self):
        with self._lock:
            self._capture = {}
            self._started = time.time()

    # ------------------------------------------------------------------ Antworten der Firmware
    def on_gcode_received(self, comm, line, *args, **kwargs):
        if self._capture is None:
            return line
        try:
            self._parse(line)
        except Exception:
            self._logger.exception("Zeile nicht lesbar: %r", line)
        return line

    def _parse(self, line):
        s = line.strip()
        with self._lock:
            if self._capture is None:
                return
            if time.time() - self._started > CAPTURE_TIMEOUT:
                self._capture = None
                self._send({"type": "error", "msg": "Keine Antwort auf M503."})
                return
            if s.startswith("ok"):
                # das ok eines frueheren Befehls beendet nichts, erst das nach den M503-Zeilen
                if self._capture:
                    data, self._capture = self._capture, None
                    self._send({"type": "settings", "data": data})
                return
            while s.startswith("echo:"):
                s = s[5:].strip()
            m = LINE_RE.match(s)
            if not m or m.group(1) not in WATCH:
                return
            params = {k: float(v) for k, v in PARAM_RE.findall(m.group(2))}
            key = m.group(1)
            if key in PER_TOOL:
                key += " T%d" % int(params.get("T", 0))
            self._capture[key] = params

    def _send(self, payload):
        self._plugin_manager.send_plugin_message(self._identifier, payload)


__plugin_name__ = "3DArtmaker EEPROM Renkforce"
__plugin_description__ = ("Renkforce-Einstellungen der Marlin-RFxxxx-Firmware ändern: Filament/Düse, "
                          "Hotend-Typ, Sense Offset, Flusskompensation, Notfall-Pause, Motorstrom")
__plugin_author__ = "Dennis Rupprecht"
__plugin_url__ = "https://github.com/Dennis02121978/Marlin-RFxxxx"
__plugin_license__ = "GPLv3"
__plugin_pythoncompat__ = ">=3.7,<4"


def __plugin_load__():
    global __plugin_implementation__, __plugin_hooks__
    __plugin_implementation__ = ArtmakerEEPROMPlugin()
    __plugin_hooks__ = {
        "octoprint.comm.protocol.gcode.received": __plugin_implementation__.on_gcode_received,
    }
