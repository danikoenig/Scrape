#pragma once

#include <juce_core/juce_core.h>
#include <vector>

// PAGE-Modus: JavaScript, das beim Laden jeder Seite eingeschleust wird (Hauptframe).
// - Web Audio: jede Verbindung zu ctx.destination wird zusaetzlich an einen Mess-Knoten gehaengt.
// - <audio>/<video>: erst bei Aufnahme-Start (und nur bei gleicher Herkunft oder blob:) ueber
//   createMediaElementSource umgeleitet. WebKit hat kein captureStream() fuer Media-Elemente,
//   und Cross-Origin-Medien wuerden dabei stumm. Solche Seiten gehen nur mit TAP.
// Die Daten kommen als Float32 (interleaved L/R) in Base64 ueber die JUCE-Bruecke.
namespace PageCapture
{
    inline const char* script()
    {
        return R"JS(
(function () {
  if (window.__scrape) return;
  var S = window.__scrape = { armed: false, ctxs: new Map(), hooked: new WeakSet(), mctx: null };
  var AC = window.AudioContext || window.webkitAudioContext;
  function emit(id, obj) { try { window.__JUCE__.backend.emitEvent(id, obj); } catch (e) {} }
  function status(msg) { emit('scrapeStatus', { msg: msg }); }
  if (!AC || !window.AudioNode) return;
  var origConnect = AudioNode.prototype.connect;
  var origDisconnect = AudioNode.prototype.disconnect;

  function b64(f32) {
    var u8 = new Uint8Array(f32.buffer), s = '', CH = 0x8000;
    for (var i = 0; i < u8.length; i += CH) s += String.fromCharCode.apply(null, u8.subarray(i, i + CH));
    return btoa(s);
  }

  function tapFor(ctx) {
    var sp = S.ctxs.get(ctx);
    if (sp) return sp;
    sp = ctx.createScriptProcessor(4096, 2, 2);
    var mute = ctx.createGain();
    mute.gain.value = 0;
    sp.onaudioprocess = function (e) {
      if (!S.armed) return;
      var inb = e.inputBuffer, l = inb.getChannelData(0);
      var r = inb.numberOfChannels > 1 ? inb.getChannelData(1) : l;
      var n = l.length, out = new Float32Array(n * 2);
      for (var i = 0; i < n; i++) { out[2 * i] = l[i]; out[2 * i + 1] = r[i]; }
      emit('scrapeAudio', { sr: ctx.sampleRate, n: n, d: b64(out) });
    };
    origConnect.call(sp, mute);
    origConnect.call(mute, ctx.destination);
    S.ctxs.set(ctx, sp);
    return sp;
  }

  AudioNode.prototype.connect = function (dest) {
    var r = origConnect.apply(this, arguments);
    try {
      if (window.AudioDestinationNode && dest instanceof AudioDestinationNode && this.context === dest.context)
        origConnect.call(this, tapFor(this.context));
    } catch (e) {}
    return r;
  };

  AudioNode.prototype.disconnect = function (dest) {
    try {
      if (window.AudioDestinationNode && dest instanceof AudioDestinationNode)
        origDisconnect.call(this, tapFor(this.context));
    } catch (e) {}
    return origDisconnect.apply(this, arguments);
  };

  function safeToHook(el) {
    var u = el.currentSrc || el.src || '';
    if (!u || u.indexOf('blob:') === 0 || u.indexOf('data:') === 0) return true;
    try { return new URL(u, location.href).origin === location.origin || el.crossOrigin !== null; }
    catch (e) { return false; }
  }

  function hook(el) {
    if (S.hooked.has(el)) return;
    S.hooked.add(el);
    if (!safeToHook(el)) {
      status('This page plays audio from another origin. PAGE mode cannot capture it, use TAP.');
      return;
    }
    try {
      if (!S.mctx) S.mctx = new AC();
      var src = S.mctx.createMediaElementSource(el);
      src.connect(S.mctx.destination);
      if (S.mctx.state === 'suspended') S.mctx.resume();
    } catch (e) {
      status('Could not hook a media element: ' + e.message);
    }
  }

  S.arm = function (on) {
    S.armed = !!on;
    if (!on) return;
    try {
      document.querySelectorAll('audio,video').forEach(function (el) { if (!el.paused) hook(el); });
    } catch (e) {}
    S.ctxs.forEach(function (sp, ctx) { if (ctx.state === 'suspended') ctx.resume(); });
    status('Capturing page audio');
  };

  // WebKit startet AudioContexts nur nach einer Nutzer-Geste. Der REC-Klick ist nativ, also zaehlt er nicht:
  // beim ersten Klick/Tastendruck in der Seite den Kontext anlegen und starten.
  function unlock() {
    try {
      if (!S.mctx) S.mctx = new AC();
      if (S.mctx.state === 'suspended') S.mctx.resume();
      S.ctxs.forEach(function (sp, ctx) { if (ctx.state === 'suspended') ctx.resume(); });
    } catch (e) {}
  }
  ['pointerdown', 'keydown', 'touchend', 'click'].forEach(function (ev) { document.addEventListener(ev, unlock, true); });

  document.addEventListener('play', function (e) {
    if (S.armed && e.target instanceof HTMLMediaElement) hook(e.target);
  }, true);
})();
)JS";
    }

    // Ein Chunk von der Seite: { sr, n, d(base64 float32 interleaved) }. false bei ungueltigen Daten.
    inline bool decode (const juce::var& v, std::vector<float>& left, std::vector<float>& right, double& sampleRate)
    {
        if (! v.isObject())
            return false;
        const double sr = (double) v.getProperty ("sr", 0.0);
        const int n = (int) v.getProperty ("n", 0);
        const auto data = v.getProperty ("d", juce::var()).toString();
        if (sr < 8000.0 || sr > 384000.0 || n <= 0 || n > 65536 || data.isEmpty())
            return false;

        juce::MemoryOutputStream mos;
        if (! juce::Base64::convertFromBase64 (mos, data))
            return false;
        if (mos.getDataSize() != (size_t) n * 2 * sizeof (float))
            return false;

        const auto* f = static_cast<const float*> (mos.getData());
        left.resize ((size_t) n);
        right.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            left[(size_t) i] = f[2 * i];
            right[(size_t) i] = f[2 * i + 1];
        }
        sampleRate = sr;
        return true;
    }
}
