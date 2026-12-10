(() => {
  "use strict";

  const hostEl = document.getElementById("alphatab-host");
  const viewportEl = document.getElementById("score-viewport");
  const emptyEl = document.getElementById("empty-state");
  const bannerEl = document.getElementById("status-banner");
  const ytDockEl = document.getElementById("youtube-dock");
  const ytStatePill = document.getElementById("yt-state-pill");

  let api = null;
  let currentMode = "alphaTabSynth"; // alphaTabSynth | localAudioNative | youtubeIframe
  let currentTheme = "dark";
  let currentLayout = "page";
  let currentZoom = 1.0;
  let currentSpeed = 1.0;
  let scoreLoaded = false;
  let activeSoundFontId = "initial";
  let sfLoadStartMs = 0;

  // Official YouTube IFrame API state
  let ytApiLoading = false;
  let ytApiReady = false;
  let ytPlayer = null;
  let ytPendingVideoId = null;
  let ytPollTimer = null;

  function emitToNative(type, payload) {
    try {
      if (window.__JUCE__ && window.__JUCE__.backend && typeof window.__JUCE__.backend.emitEvent === "function") {
        window.__JUCE__.backend.emitEvent("omnitabsEvent", Object.assign({ type }, payload || {}));
      }
    } catch (err) {
      // Ignore bridge errors in standalone browser testing
    }
  }

  function showBanner(msg) {
    if (!msg) {
      bannerEl.classList.add("hidden");
      bannerEl.textContent = "";
      return;
    }
    bannerEl.textContent = msg;
    bannerEl.classList.remove("hidden");
  }

  function buildResourcesForTheme(theme) {
    if (theme === "light") {
      return {
        staffLineColor: "#B0B5B8",
        barSeparatorColor: "#8C9296",
        mainGlyphColor: "#181A1B",
        secondaryGlyphColor: "#4D5356",
        scoreInfoColor: "#181A1B",
        barNumberColor: "#8F5A2B"
      };
    }
    return {
      staffLineColor: "#3C4142",
      barSeparatorColor: "#505658",
      mainGlyphColor: "#E1E3DF",
      secondaryGlyphColor: "#A0A7A5",
      scoreInfoColor: "#E1E3DF",
      barNumberColor: "#C18B59"
    };
  }

  function initAlphaTab() {
    if (typeof window.alphaTab === "undefined") {
      showBanner("Error: alphaTab.min.js no se cargó desde omnitabs_assets/vendor/.");
      emitToNative("error", { message: "alphaTab.min.js no disponible" });
      return;
    }

    sfLoadStartMs = performance.now();

    const settings = {
      core: {
        useWorkers: false, // Runs reliably inside JUCE WebView2 virtual origin without worker CORS issues
        fontDirectory: "./vendor/font/"
      },
      display: {
        scale: currentZoom,
        layoutMode: window.alphaTab.LayoutMode.Page,
        resources: buildResourcesForTheme(currentTheme)
      },
      player: {
        enablePlayer: true,
        enableCursor: true,
        enableUserInteraction: true,
        // Load active SoundFont from C++ SoundFontManager (MS_Basic.sf3 / FluidR3Mono_GM.sf3 / sonivox.sf2 / user SF2/SF3)
        soundFont: "./__active_soundfont?v=init",
        scrollElement: viewportEl
      }
    };

    api = new window.alphaTab.AlphaTabApi(hostEl, settings);
    api.masterVolume = 0.85;

    if (api.soundFontLoaded && typeof api.soundFontLoaded.on === "function") {
      api.soundFontLoaded.on(() => {
        const elapsedMs = Math.round(performance.now() - sfLoadStartMs);
        emitToNative("soundFontStatus", {
          ok: true,
          bankId: activeSoundFontId,
          loadTimeMs: elapsedMs,
          sampleRate: (api.player && api.player.output && api.player.output.sampleRate) ? api.player.output.sampleRate : 44100
        });
      });
    }

    if (api.soundFontLoadFailed && typeof api.soundFontLoadFailed.on === "function") {
      api.soundFontLoadFailed.on((err) => {
        const msg = (err && err.message) ? err.message : String(err);
        showBanner("Error cargando SoundFont: " + msg);
        emitToNative("soundFontStatus", {
          ok: false,
          bankId: activeSoundFontId,
          message: msg
        });
      });
    }

    api.scoreLoaded.on((score) => {
      scoreLoaded = true;
      emptyEl.classList.add("hidden");
      showBanner("");
      const tracks = (score.tracks || []).map((t, idx) => {
        const pi = t.playbackInfo || {};
        const isPerc = !!t.isPercussion || pi.primaryChannel === 9;
        return {
          index: idx,
          name: t.name || ("Track " + (idx + 1)),
          shortName: t.shortName || "",
          isPercussion: isPerc,
          program: typeof pi.program === "number" ? pi.program : 0,
          primaryChannel: typeof pi.primaryChannel === "number" ? pi.primaryChannel : idx,
          secondaryChannel: typeof pi.secondaryChannel === "number" ? pi.secondaryChannel : idx,
          volume: typeof pi.volume === "number" ? pi.volume : 15
        };
      });
      const masterBars = score.masterBars ? score.masterBars.length : 0;
      emitToNative("scoreLoaded", {
        title: score.title || "",
        artist: score.artist || "",
        album: score.album || "",
        tempo: score.tempo || 120,
        barCount: masterBars,
        alphaTabVersion: "1.9.0",
        tracks
      });
    });

    api.playerPositionChanged.on((e) => {
      if (currentMode === "alphaTabSynth") {
        emitToNative("positionChanged", {
          currentTimeMs: e.currentTime || 0,
          endTimeMs: e.endTime || 0,
          currentTick: e.currentTick || 0,
          endTick: e.endTick || 0
        });
      }
    });

    api.playerStateChanged.on((e) => {
      if (currentMode === "alphaTabSynth") {
        emitToNative("stateChanged", {
          playing: e.state === window.alphaTab.synth.PlayerState.Playing
        });
      }
    });

    api.beatMouseDown.on((beat) => {
      try {
        const barIndex = beat && beat.voice && beat.voice.bar && beat.voice.bar.masterBar
          ? beat.voice.bar.masterBar.index : 0;
        const barPosition = (beat && beat.voice && beat.voice.bar && beat.voice.bar.masterBar)
          ? Math.max(0, Math.min(0.999, (beat.absoluteDisplayStart || 0) / Math.max(1, beat.voice.bar.masterBar.calculateDuration())))
          : 0;
        emitToNative("beatClicked", { barIndex, barPosition });
      } catch (_) {}
    });

    api.error.on((err) => {
      const msg = (err && err.message) ? err.message : String(err);
      showBanner("Error al abrir partitura: " + msg);
      emitToNative("error", { message: msg });
    });

    emitToNative("ready", { version: "1.9.0" });
  }

  function decodeBase64ToUint8Array(b64) {
    const clean = String(b64 || "").replace(/\s+/g, "");
    const bin = window.atob(clean);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; ++i) {
      bytes[i] = bin.charCodeAt(i);
    }
    return bytes;
  }

  function applyTheme(theme) {
    currentTheme = (theme === "light") ? "light" : "dark";
    document.body.classList.toggle("theme-light", currentTheme === "light");
    document.body.classList.toggle("theme-dark", currentTheme !== "light");
    if (api) {
      Object.assign(api.settings.display.resources, buildResourcesForTheme(currentTheme));
      api.updateSettings();
      if (scoreLoaded) api.render();
    }
  }

  function ensureYouTubeApiLoaded() {
    if (ytApiReady || ytApiLoading) return;
    ytApiLoading = true;
    window.onYouTubeIframeAPIReady = () => {
      ytApiReady = true;
      ytApiLoading = false;
      if (ytPendingVideoId) {
        createOrLoadYouTubePlayer(ytPendingVideoId);
      }
    };
    const tag = document.createElement("script");
    tag.src = "https://www.youtube.com/iframe_api";
    tag.onerror = () => {
      ytApiLoading = false;
      ytStatePill.textContent = "Sin red";
      emitToNative("youtubeState", { state: "error", message: "No se pudo cargar YouTube IFrame API (sin conexión)." });
    };
    document.head.appendChild(tag);
  }

  function startYtPolling() {
    stopYtPolling();
    ytPollTimer = window.setInterval(() => {
      if (!ytPlayer || typeof ytPlayer.getCurrentTime !== "function") return;
      if (currentMode !== "youtubeIframe") return;
      try {
        const state = ytPlayer.getPlayerState();
        if (state === 1) { // PLAYING
          const ms = ytPlayer.getCurrentTime() * 1000.0;
          if (api && api.player && typeof api.player.updatePosition === "function") {
            api.player.updatePosition(ms);
          }
          emitToNative("youtubePosition", {
            currentTimeMs: ms,
            durationMs: (ytPlayer.getDuration ? ytPlayer.getDuration() : 0) * 1000.0
          });
        }
      } catch (_) {}
    }, 50);
  }

  function stopYtPolling() {
    if (ytPollTimer !== null) {
      window.clearInterval(ytPollTimer);
      ytPollTimer = null;
    }
  }

  function createOrLoadYouTubePlayer(videoId) {
    ytPendingVideoId = videoId;
    ytDockEl.classList.remove("hidden");

    if (!ytApiReady || typeof window.YT === "undefined" || !window.YT.Player) {
      ytStatePill.textContent = "Cargando API...";
      ensureYouTubeApiLoaded();
      return;
    }

    if (ytPlayer && typeof ytPlayer.loadVideoById === "function") {
      ytPlayer.loadVideoById(videoId);
      ytStatePill.textContent = "Cargado";
      return;
    }

    ytPlayer = new window.YT.Player("yt-player", {
      videoId,
      width: "100%",
      height: "100%",
      playerVars: {
        enablejsapi: 1,
        rel: 0,
        modestbranding: 1,
        playsinline: 1
      },
      events: {
        onReady: () => {
          ytStatePill.textContent = "Listo";
          emitToNative("youtubeState", { state: "ready", videoId });
        },
        onStateChange: (ev) => {
          const st = ev.data;
          if (st === 1) {
            ytStatePill.textContent = "Reproduciendo";
            startYtPolling();
            emitToNative("youtubeState", { state: "playing" });
          } else if (st === 2) {
            ytStatePill.textContent = "Pausado";
            emitToNative("youtubeState", { state: "paused" });
          } else if (st === 3) {
            ytStatePill.textContent = "Buffering";
            emitToNative("youtubeState", { state: "buffering" });
          } else if (st === 0) {
            ytStatePill.textContent = "Fin";
            stopYtPolling();
            emitToNative("youtubeState", { state: "ended" });
          }
        },
        onError: (ev) => {
          ytStatePill.textContent = "Error " + ev.data;
          stopYtPolling();
          emitToNative("youtubeState", { state: "error", code: ev.data });
        }
      }
    });
  }

  window.OmniTabsBridge = {
    async loadScoreUrl(url) {
      if (!api) return;
      try {
        const res = await fetch(url, { cache: "no-store" });
        if (!res.ok) throw new Error("HTTP " + res.status);
        const buf = await res.arrayBuffer();
        api.load(new Uint8Array(buf));
      } catch (err) {
        showBanner("Error cargando partitura: " + (err && err.message ? err.message : String(err)));
      }
    },

    async loadSoundFontUrl(url, bankId) {
      if (!api) return;
      activeSoundFontId = bankId || "custom";
      sfLoadStartMs = performance.now();
      showBanner("Cargando banco de sonido (" + activeSoundFontId + ")...");
      try {
        const res = await fetch(url, { cache: "no-store" });
        if (!res.ok) throw new Error("HTTP " + res.status);
        const buf = await res.arrayBuffer();
        if (typeof api.resetSoundFonts === "function") {
          api.resetSoundFonts();
        }
        api.loadSoundFont(new Uint8Array(buf), false);
        showBanner("");
      } catch (err) {
        const msg = err && err.message ? err.message : String(err);
        showBanner("Error cargando SoundFont: " + msg);
        emitToNative("soundFontStatus", { ok: false, bankId: activeSoundFontId, message: msg });
      }
    },

    loadScoreBase64(b64) {
      if (!api) return;
      try {
        const data = decodeBase64ToUint8Array(b64);
        api.load(data);
      } catch (err) {
        showBanner("Error decodificando partitura: " + err.message);
      }
    },

    setMode(mode) {
      currentMode = mode || "alphaTabSynth";
      if (!api) return;
      if (currentMode === "alphaTabSynth") {
        stopYtPolling();
        if (ytPlayer && typeof ytPlayer.pauseVideo === "function") ytPlayer.pauseVideo();
        api.settings.player.playerMode = window.alphaTab.PlayerMode.EnabledSynthesizer;
        api.updateSettings();
      } else {
        if (api.player) api.pause();
        api.settings.player.playerMode = window.alphaTab.PlayerMode.EnabledExternalMedia;
        api.updateSettings();
      }
      ytDockEl.classList.toggle("hidden", currentMode !== "youtubeIframe" && !ytPendingVideoId);
    },

    play() {
      if (currentMode === "alphaTabSynth" && api) api.play();
      else if (currentMode === "youtubeIframe" && ytPlayer && ytPlayer.playVideo) ytPlayer.playVideo();
    },

    pause() {
      if (currentMode === "alphaTabSynth" && api) api.pause();
      else if (currentMode === "youtubeIframe" && ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();
    },

    stop() {
      if (api) api.stop();
      if (ytPlayer && ytPlayer.stopVideo) ytPlayer.stopVideo();
      stopYtPolling();
    },

    seekMs(ms) {
      const target = Math.max(0, Number(ms) || 0);
      if (currentMode === "alphaTabSynth" && api) {
        api.timePosition = target;
      } else if (currentMode === "youtubeIframe" && ytPlayer && ytPlayer.seekTo) {
        ytPlayer.seekTo(target / 1000.0, true);
      }
    },

    setSpeed(speed) {
      currentSpeed = Math.max(0.25, Math.min(2.0, Number(speed) || 1.0));
      if (api) api.playbackSpeed = currentSpeed;
      if (ytPlayer && typeof ytPlayer.setPlaybackRate === "function") {
        ytPlayer.setPlaybackRate(currentSpeed);
      }
    },

    setTrack(trackIndex) {
      if (!api || !api.score || !api.score.tracks) return;
      const idx = Math.max(0, Math.min(api.score.tracks.length - 1, Number(trackIndex) || 0));
      api.renderTracks([api.score.tracks[idx]]);
    },

    setTrackMute(trackIndex, muted) {
      if (!api || !api.score || !api.score.tracks) return;
      const idx = Math.max(0, Math.min(api.score.tracks.length - 1, Number(trackIndex) || 0));
      api.changeTrackMute([api.score.tracks[idx]], !!muted);
    },

    setTrackSolo(trackIndex, solo) {
      if (!api || !api.score || !api.score.tracks) return;
      const idx = Math.max(0, Math.min(api.score.tracks.length - 1, Number(trackIndex) || 0));
      api.changeTrackSolo([api.score.tracks[idx]], !!solo);
    },

    setTrackVolume(trackIndex, volume) {
      if (!api || !api.score || !api.score.tracks) return;
      const idx = Math.max(0, Math.min(api.score.tracks.length - 1, Number(trackIndex) || 0));
      const v = Math.max(0.0, Math.min(1.5, Number(volume)));
      api.changeTrackVolume([api.score.tracks[idx]], v);
    },

    setMasterVolume(volume) {
      if (!api) return;
      api.masterVolume = Math.max(0.0, Math.min(1.5, Number(volume)));
    },

    applyFullMixState(mixJson) {
      if (!api || !api.score || !api.score.tracks) return;
      try {
        const data = JSON.parse(mixJson || "{}");
        if (typeof data.masterSynthVolume === "number") {
          api.masterVolume = Math.max(0.0, Math.min(1.5, data.masterSynthVolume));
        }
        if (Array.isArray(data.tracks)) {
          for (const t of data.tracks) {
            const idx = Number(t.trackIndex);
            if (idx >= 0 && idx < api.score.tracks.length) {
              const track = api.score.tracks[idx];
              api.changeTrackMute([track], !!t.muted);
              api.changeTrackSolo([track], !!t.solo);
              if (typeof t.volume === "number") {
                api.changeTrackVolume([track], Math.max(0.0, Math.min(1.5, t.volume)));
              }
            }
          }
        }
      } catch (_) {}
    },

    setLayout(layout) {
      currentLayout = (layout === "horizontal") ? "horizontal" : "page";
      if (!api) return;
      api.settings.display.layoutMode = (currentLayout === "horizontal")
        ? window.alphaTab.LayoutMode.Horizontal
        : window.alphaTab.LayoutMode.Page;
      api.updateSettings();
      if (scoreLoaded) api.render();
    },

    setTheme(theme) {
      applyTheme(theme);
    },

    setZoom(zoom) {
      currentZoom = Math.max(0.6, Math.min(1.6, Number(zoom) || 1.0));
      if (!api) return;
      api.settings.display.scale = currentZoom;
      api.updateSettings();
      if (scoreLoaded) api.render();
    },

    setLoopRangeTicks(enabled, startBar, endBar) {
      if (!api || !api.score || !api.score.masterBars) return;
      api.isLooping = !!enabled;
      if (!enabled) {
        api.playbackRange = null;
        return;
      }
      const bars = api.score.masterBars;
      const s = Math.max(0, Math.min(bars.length - 1, Number(startBar) || 0));
      const e = Math.max(s, Math.min(bars.length - 1, Number(endBar) || s));
      const startTick = bars[s].start;
      const endTick = bars[e].start + bars[e].calculateDuration();
      api.playbackRange = { startTick, endTick };
    },

    applySyncPoints(flatSyncPointsJson) {
      if (!api || !api.score) return;
      try {
        const pts = JSON.parse(flatSyncPointsJson || "[]");
        if (typeof api.score.applyFlatSyncPoints === "function") {
          api.score.applyFlatSyncPoints(pts);
          if (typeof api.updateSyncPoints === "function") {
            api.updateSyncPoints();
          }
        }
      } catch (err) {
        showBanner("Error aplicando SyncMap: " + err.message);
      }
    },

    updateExternalPositionMs(ms) {
      if (api && api.player && typeof api.player.updatePosition === "function") {
        api.player.updatePosition(Math.max(0, Number(ms) || 0));
      }
    },

    loadYouTubeVideo(videoId) {
      if (!videoId) return;
      createOrLoadYouTubePlayer(videoId);
    },

    clearYouTubeVideo() {
      ytPendingVideoId = null;
      stopYtPolling();
      if (ytPlayer && typeof ytPlayer.stopVideo === "function") ytPlayer.stopVideo();
      ytDockEl.classList.add("hidden");
    },

    async convertSongsterrBundleUrl(url, requestId) {
      let songId = 0;
      let revisionId = "";
      try {
        if (!window.SongsterrConverter || !window.alphaTab) {
          throw new Error("SongsterrConverter o alphaTab no estan disponibles en WebView2.");
        }
        const resp = await fetch(url, { cache: "no-store" });
        if (!resp.ok) {
          throw new Error("HTTP " + resp.status + " leyendo paquete Songsterr");
        }
        const bundle = await resp.json();
        songId = Number(bundle && bundle.songId) || 0;
        revisionId = String((bundle && bundle.revisionId) || "");

        const score = window.SongsterrConverter.convertToScore(bundle.meta, bundle.rawTrackJsons, window.alphaTab);
        const gpBytes = window.SongsterrConverter.exportToGp(score, window.alphaTab);
        const u8 = gpBytes instanceof Uint8Array ? gpBytes : new Uint8Array(gpBytes);

        // Chunked RFC 4648 Base64 encoding to avoid call-stack overflow on large .gp files
        let binary = "";
        const chunkSize = 0x8000;
        for (let i = 0; i < u8.length; i += chunkSize) {
          const slice = u8.subarray(i, Math.min(i + chunkSize, u8.length));
          binary += String.fromCharCode.apply(null, slice);
        }
        const gpBase64 = btoa(binary);

        emitToNative("songsterrConverted", {
          requestId: Number(requestId) || 0,
          ok: true,
          songId,
          revisionId,
          gpBase64,
          barCount: score && score.masterBars ? score.masterBars.length : 0,
          trackCount: score && score.tracks ? score.tracks.length : 0,
          tempo: (score && typeof score.tempo === "number" && score.tempo > 0) ? score.tempo : 120
        });
      } catch (err) {
        emitToNative("songsterrConverted", {
          requestId: Number(requestId) || 0,
          ok: false,
          songId,
          revisionId,
          error: (err && err.message) ? err.message : String(err)
        });
      }
    }
  };

  window.addEventListener("DOMContentLoaded", initAlphaTab);
})();
