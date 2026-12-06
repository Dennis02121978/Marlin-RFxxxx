/* 3DArtmaker Heatmap Renkforce: Heatmap und 3D-Ansicht der Z-Kompensationsmatrix (M3013 P1) */
$(function () {
  // Farbskala blau (tief) - gruen - gelb - rot (hoch)
  var STOPS = [[0, [49, 54, 149]], [0.25, [69, 117, 180]], [0.45, [116, 173, 209]], [0.5, [171, 221, 164]],
               [0.65, [254, 224, 139]], [0.8, [244, 109, 67]], [1, [165, 0, 38]]];
  function color(t, shade) {
    t = Math.max(0, Math.min(1, t));
    for (var i = 1; i < STOPS.length; i++) {
      if (t <= STOPS[i][0]) {
        var a = STOPS[i - 1], b = STOPS[i], f = (t - a[0]) / (b[0] - a[0] || 1);
        var c = [0, 1, 2].map(function (k) { return (a[1][k] + (b[1][k] - a[1][k]) * f) * (shade || 1); });
        return "rgb(" + c.map(function (v) { return Math.round(Math.min(255, v)); }).join(",") + ")";
      }
    }
    return "rgb(165,0,38)";
  }

  var textColor = "#555";

  function ArtmakerHeatmapViewModel(parameters) {
    var self = this;
    self.printerState = parameters[0];

    self.slots = [{ v: 0, n: "aktive Matrix" }];
    for (var i = 1; i <= 9; i++) self.slots.push({ v: i, n: "Matrix " + i });
    self.slot = ko.observable(0);
    self.busy = ko.observable(false);
    self.error = ko.observable("");
    self.data = ko.observable(null);
    self.view = ko.observable("2d");
    self.angle = ko.observable(35);
    self.exaggerate = ko.observable(60);

    self.canUse = ko.pureComputed(function () { return self.printerState.isOperational() && !self.busy(); });
    self.canSelect = ko.pureComputed(function () {
      var d = self.data();
      return self.canUse() && !self.printerState.isPrinting() && !self.printerState.isPaused()
        && self.slot() > 0 && !(d && d.active === Number(self.slot()));
    });

    self.stats = ko.pureComputed(function () {
      var d = self.data();
      if (!d) return null;
      var all = [].concat.apply([], d.z), min = Math.min.apply(null, all), max = Math.max.apply(null, all);
      var mean = all.reduce(function (s, v) { return s + v; }, 0) / all.length;
      return { min: min.toFixed(3), max: max.toFixed(3), range: (max - min).toFixed(3), mean: mean.toFixed(3),
               points: d.xs.length + " × " + d.ys.length };
    });

    function call(cmd, args) {
      self.error(""); self.busy(true);
      OctoPrint.simpleApiCommand("artmaker_heatmap_renkforce", cmd, args).done(function (r) {
        if (!r.ok) { self.busy(false); self.error(r.error); }
      }).fail(function () { self.busy(false); self.error("Anfrage fehlgeschlagen."); });
      setTimeout(function () { if (self.busy()) { self.busy(false); self.error("Keine Antwort vom Drucker."); } }, 35000);
    }
    self.read = function () { call("read", { slot: Number(self.slot()) }); };
    self.select = function () {
      if (confirm("Matrix " + self.slot() + " als aktive Heizbett-Matrix setzen? Sie gilt dann für die nächsten Drucke."))
        call("select", { slot: Number(self.slot()) });
    };

    self.onDataUpdaterPluginMessage = function (plugin, msg) {
      if (plugin !== "artmaker_heatmap_renkforce") return;
      self.busy(false);
      if (msg.type === "error") { self.error(msg.msg); self.data(null); return; }
      if (msg.type === "matrix") { self.data(msg); self.draw(); }
    };

    // ---------------------------------------------------------------- Zeichnen
    self.draw = function () {
      var d = self.data(), cv = document.getElementById("artmaker_heatmap_renkforce_canvas");
      if (!d || !cv) return;
      var w = cv.parentNode.clientWidth || 800;
      cv.width = w; cv.height = Math.round(Math.min(560, w * 0.62));
      var g = cv.getContext("2d");
      g.clearRect(0, 0, cv.width, cv.height);
      // Schriftfarbe vom OctoPrint-Design (hell oder dunkel)
      textColor = window.getComputedStyle(cv.parentNode).color || "#555";
      var all = [].concat.apply([], d.z), min = Math.min.apply(null, all), max = Math.max.apply(null, all);
      var span = max - min || 0.001;
      if (self.view() === "2d") draw2d(g, cv, d, min, span); else draw3d(g, cv, d, min, span);
      legend(g, cv, min, max);
    };

    function draw2d(g, cv, d, min, span) {
      var nx = d.xs.length, ny = d.ys.length, L = 52, T = 16, R = 90, B = 40;
      var cw = (cv.width - L - R) / nx, ch = (cv.height - T - B) / ny;
      g.font = Math.max(9, Math.min(13, cw / 4.2)) + "px sans-serif";
      g.textAlign = "center"; g.textBaseline = "middle";
      for (var j = 0; j < ny; j++) {
        for (var i = 0; i < nx; i++) {
          var v = d.z[j][i], t = (v - min) / span;
          var x = L + i * cw, y = T + (ny - 1 - j) * ch;   // vorne (erste Zeile) unten
          g.fillStyle = color(t); g.fillRect(x, y, cw + 0.5, ch + 0.5);
          if (cw > 34 && ch > 16) {
            g.fillStyle = t < 0.3 || t > 0.85 ? "#fff" : "#222";
            g.fillText(v.toFixed(3), x + cw / 2, y + ch / 2);
          }
        }
      }
      g.fillStyle = textColor; g.font = "11px sans-serif";
      for (i = 0; i < nx; i++) if (nx < 14 || i % 2 === 0) g.fillText(Math.round(d.xs[i]), L + (i + 0.5) * cw, cv.height - B + 12);
      g.textAlign = "right";
      for (j = 0; j < ny; j++) g.fillText(Math.round(d.ys[j]), L - 6, T + (ny - 1 - j + 0.5) * ch);
      g.textAlign = "center";
      g.fillText("X (mm)  –  vorne", L + (cv.width - L - R) / 2, cv.height - 10);
      g.save(); g.translate(12, T + (cv.height - T - B) / 2); g.rotate(-Math.PI / 2); g.fillText("Y (mm)", 0, 0); g.restore();
    }

    function draw3d(g, cv, d, min, span) {
      var nx = d.xs.length, ny = d.ys.length, R = 90;
      var xr = d.xs[nx - 1] - d.xs[0] || 1, yr = d.ys[ny - 1] - d.ys[0] || 1;
      var a = self.angle() * Math.PI / 180, ca = Math.cos(a), sa = Math.sin(a);
      var size = Math.max(xr, yr), zs = size * self.exaggerate() / 100 / span;
      function proj(i, j) {
        // vorne (erste Zeile) unten und nah am Betrachter
        var x = (d.xs[i] - d.xs[0] - xr / 2) / size, y = -(d.ys[j] - d.ys[0] - yr / 2) / size;
        var z = (d.z[j][i] - min - span / 2) * zs / size;
        var rx = x * ca - y * sa, ry = x * sa + y * ca;
        return { x: rx, y: ry * 0.5 - z * 0.9, depth: ry };
      }
      var pts = [], i, j;
      for (j = 0; j < ny; j++) { pts[j] = []; for (i = 0; i < nx; i++) pts[j][i] = proj(i, j); }
      var sc = Math.min((cv.width - R - 20) / 1.5, cv.height / 1.25), cx = (cv.width - R) / 2, cy = cv.height / 2;
      var quads = [];
      for (j = 0; j < ny - 1; j++) for (i = 0; i < nx - 1; i++) {
        var q = [pts[j][i], pts[j][i + 1], pts[j + 1][i + 1], pts[j + 1][i]];
        var v = (d.z[j][i] + d.z[j][i + 1] + d.z[j + 1][i + 1] + d.z[j + 1][i]) / 4;
        quads.push({ q: q, t: (v - min) / span, depth: (q[0].depth + q[2].depth) / 2,
                     slope: (d.z[j][i + 1] - d.z[j][i]) / span });
      }
      quads.sort(function (p, q) { return p.depth - q.depth; });   // hinten (oben im Bild) zuerst
      quads.forEach(function (o) {
        g.beginPath();
        o.q.forEach(function (p, k) { var X = cx + p.x * sc, Y = cy + p.y * sc; if (k) g.lineTo(X, Y); else g.moveTo(X, Y); });
        g.closePath();
        g.fillStyle = color(o.t, 0.92 + 0.08 * Math.max(-1, Math.min(1, o.slope * 4)));
        g.fill(); g.strokeStyle = "rgba(0,0,0,0.25)"; g.lineWidth = 0.6; g.stroke();
      });
      var f = proj(Math.floor(nx / 2), 0);
      g.fillStyle = textColor; g.font = "12px sans-serif"; g.textAlign = "center";
      g.fillText("vorne", cx + f.x * sc, Math.min(cv.height - 6, cy + f.y * sc + 28));
    }

    function legend(g, cv, min, max) {
      var x = cv.width - 70, y0 = 20, h = cv.height - 60;
      for (var k = 0; k < h; k++) { g.fillStyle = color(1 - k / h); g.fillRect(x, y0 + k, 16, 1.5); }
      g.strokeStyle = "#999"; g.strokeRect(x, y0, 16, h);
      g.fillStyle = textColor; g.font = "11px sans-serif"; g.textAlign = "left"; g.textBaseline = "middle";
      g.fillText(max.toFixed(3), x + 20, y0); g.fillText(((min + max) / 2).toFixed(3), x + 20, y0 + h / 2);
      g.fillText(min.toFixed(3), x + 20, y0 + h); g.fillText("mm", x, y0 + h + 16);
    }

    self.view.subscribe(function () { setTimeout(self.draw, 0); });
    self.angle.subscribe(function () { self.draw(); });
    self.exaggerate.subscribe(function () { self.draw(); });
    $(window).on("resize", function () { self.draw(); });

    // beim Oeffnen des Tabs lesen, auch wenn die Verbindung erst danach kommt
    self.tabActive = false;
    function autoRead() { if (self.tabActive && !self.data() && !self.error() && self.canUse()) self.read(); }
    self.onTabChange = function (current) {
      self.tabActive = current === "#tab_plugin_artmaker_heatmap_renkforce";
      if (!self.tabActive) return;
      if (self.data()) setTimeout(self.draw, 50); else autoRead();
    };
    self.printerState.isOperational.subscribe(function () { setTimeout(autoRead, 1500); });
  }

  OCTOPRINT_VIEWMODELS.push({
    construct: ArtmakerHeatmapViewModel,
    dependencies: ["printerStateViewModel"],
    elements: ["#tab_plugin_artmaker_heatmap_renkforce"]
  });
});
