/* 3DArtmaker EEPROM Renkforce: Renkforce-Werte aus M503 anzeigen und mit M500 speichern */
$(function () {
  function ArtmakerEEPROMViewModel(parameters) {
    var self = this;
    self.printerState = parameters[0];
    self.loginState = parameters[1];

    self.busy = ko.observable(false);
    self.loaded = ko.observable(false);
    self.message = ko.observable("");
    self.error = ko.observable("");
    self.dual = ko.observable(false);
    self.microsteps = ko.observable("");

    self.filaments = ["1.75", "2.85", "3.00"];
    self.nozzles = ["0.20", "0.30", "0.40", "0.50", "0.60", "0.80", "1.00"];
    self.hotends = [
      { v: "1", n: "V1" }, { v: "2", n: "V2 Original" }, { v: "3", n: "V3" }, { v: "4", n: "E3D" }
    ];

    // Felder: Name -> [Befehl-Schluessel, Parameter, Nachkommastellen]
    var FIELDS = {
      t0_fil: ["M3931 T0", "F", 2], t0_noz: ["M3931 T0", "D", 2],
      t1_fil: ["M3931 T1", "F", 2], t1_noz: ["M3931 T1", "D", 2],
      t0_hot: ["M3930 T0", "S", 0], t1_hot: ["M3930 T1", "S", 0],
      sense_p: ["M3909", "P", 0], sense_s: ["M3909", "S", 0], sense_a: ["M3909", "A", -1],
      flow_s: ["M3911", "S", 0], flow_f: ["M3911", "F", 0], flow_l: ["M3911", "L", 0], flow_h: ["M3911", "H", 0],
      pause_l: ["M3075", "L", 0], pause_h: ["M3075", "H", 0],
      estop_s: ["M3076", "S", 0], estop_p: ["M3076", "P", 0],
      probe_s: ["M3050", "S", 0],
      dzcomp: ["M3920", "S", -1],
      ppos_x: ["M3105", "X", 0], ppos_y: ["M3105", "Y", 0], ppos_z: ["M3105", "Z", 0],
      tone_k: ["M3924", "K", -1], tone_m: ["M3924", "M", -1],
      cur_x: ["M906 T0", "X", 0], cur_y: ["M906 T0", "Y", 0], cur_z: ["M906 T0", "Z", 0],
      cur_e0: ["M906 T0", "E", 0], cur_e1: ["M906 T1", "E", 0]
    };
    var orig = {};
    Object.keys(FIELDS).forEach(function (k) { self[k] = ko.observable(FIELDS[k][2] < 0 ? false : ""); });

    function fmt(v, dec) {
      if (dec < 0) return !!v;
      return dec ? Number(v).toFixed(dec) : String(Math.round(v));
    }

    self.canUse = ko.pureComputed(function () {
      return self.printerState.isOperational() && !self.busy();
    });
    self.canSave = ko.pureComputed(function () {
      return self.canUse() && self.loaded() && !self.printerState.isPrinting() && !self.printerState.isPaused();
    });

    self.read = function () {
      self.error(""); self.message("Lese Einstellungen (M503) …"); self.busy(true);
      OctoPrint.simpleApiCommand("artmaker_eeprom_renkforce", "read", {}).done(function (r) {
        if (!r.ok) { self.busy(false); self.error(r.error); self.message(""); }
      }).fail(function () { self.busy(false); self.error("Anfrage fehlgeschlagen."); self.message(""); });
      setTimeout(function () { if (self.busy()) { self.busy(false); self.message(""); self.error("Keine Antwort vom Drucker."); } }, 35000);
    };

    function build() {
      // je Befehl nur die geaenderten Gruppen senden, mit allen Parametern der Gruppe
      var groups = {};
      Object.keys(FIELDS).forEach(function (k) {
        var f = FIELDS[k], v = self[k]();
        if (!(f[0] in orig)) return;
        if (fmt(v, f[2]) !== fmt(orig[f[0]][f[1]], f[2])) groups[f[0]] = true;
      });
      var cmds = [];
      Object.keys(groups).forEach(function (key) {
        var parts = key.split(" "), cmd = [parts[0]];
        if (parts[1]) cmd.push(parts[1]);
        Object.keys(FIELDS).forEach(function (k) {
          var f = FIELDS[k];
          if (f[0] !== key) return;
          var v = self[k]();
          if (f[2] < 0) v = v ? 1 : 0;
          else if (v === "" || isNaN(Number(v))) return;
          if (key === "M3911" && (f[1] === "S" || f[1] === "F")) v = -Math.abs(Number(v));   // nur Minus
          cmd.push(f[1] + fmt(v, f[2] < 0 ? 0 : f[2]));
        });
        if (parts[0] === "M3909") cmd.push("D1");   // nur speichern, nicht jetzt einschalten
        cmds.push(cmd.join(" "));
      });
      return cmds;
    }

    self.pending = ko.pureComputed(function () {
      Object.keys(FIELDS).forEach(function (k) { self[k](); });
      return self.loaded() ? build() : [];
    });

    self.save = function () {
      var cmds = build();
      if (!cmds.length) { self.message("Nichts geändert."); return; }
      self.error(""); self.message("Speichere: " + cmds.join(" · ")); self.busy(true);
      OctoPrint.simpleApiCommand("artmaker_eeprom_renkforce", "save", { commands: cmds }).done(function (r) {
        if (!r.ok) { self.busy(false); self.error(r.error); self.message(""); }
      }).fail(function () { self.busy(false); self.error("Anfrage fehlgeschlagen."); self.message(""); });
      setTimeout(function () { if (self.busy()) { self.busy(false); self.message(""); self.error("Keine Antwort vom Drucker."); } }, 35000);
    };

    self.reset = function () { apply(orig); self.message(""); };

    function apply(data) {
      Object.keys(FIELDS).forEach(function (k) {
        var f = FIELDS[k];
        if (data[f[0]] && f[1] in data[f[0]]) self[k](fmt(data[f[0]][f[1]], f[2]));
      });
    }

    self.onDataUpdaterPluginMessage = function (plugin, msg) {
      if (plugin !== "artmaker_eeprom_renkforce") return;
      if (msg.type === "error") { self.busy(false); self.message(""); self.error(msg.msg); return; }
      if (msg.type !== "settings") return;
      var d = msg.data;
      if (!d["M3931 T0"] && !d["M3909"]) {
        self.busy(false); self.message("");
        self.error("Keine RF-Einstellungen in M503 gefunden. Läuft Marlin-RFxxxx (ab v1.0.30)?");
        return;
      }
      orig = d;
      self.dual(!!d["M3931 T1"]);
      var ms = d["M350"];
      self.microsteps(ms ? ["X", "Y", "Z", "E"].filter(function (a) { return a in ms; })
        .map(function (a) { return a + " 1/" + ms[a]; }).join("   ") : "");
      apply(d);
      self.loaded(true);
      self.busy(false);
      var wasSave = self.message().indexOf("Speichere") === 0;
      self.message(wasSave ? "Gespeichert (M500) und neu gelesen." : "Eingelesen.");
    };

    // beim Oeffnen des Tabs lesen, auch wenn die Verbindung erst danach kommt
    self.tabActive = false;
    function autoRead() { if (self.tabActive && !self.loaded() && self.canUse()) self.read(); }
    self.onTabChange = function (current) { self.tabActive = current === "#tab_plugin_artmaker_eeprom_renkforce"; autoRead(); };
    self.printerState.isOperational.subscribe(function () { setTimeout(autoRead, 1500); });
    self.onEventConnected = function () { self.loaded(false); setTimeout(autoRead, 3000); };
  }

  OCTOPRINT_VIEWMODELS.push({
    construct: ArtmakerEEPROMViewModel,
    dependencies: ["printerStateViewModel", "loginStateViewModel"],
    elements: ["#tab_plugin_artmaker_eeprom_renkforce"]
  });
});
