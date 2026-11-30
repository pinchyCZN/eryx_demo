/*
 * OURS. The browser half of host/music_web.cpp, linked with
 * --js-library: the page's AudioContext (Module.eryxAudio, made on the
 * click that starts the demo, which lets it play), Web Audio's
 * decodeAudioData on the Ogg's bytes, and a gain node for the volume.
 * The demo asks to play from 0 during the load, before the decode is
 * done, so the request waits and starts when it is; host_web.cpp holds
 * the clock until then (music_web_state), so the music's 0 is the
 * demo's.
 */
mergeInto(LibraryManager.library, {
	music_web_load: function(p, n) {
		var M = { ctx: Module.eryxAudio || null, buf: null, gain: null, src: null,
		          t0: 0, off: 0, want: -1, failed: false, playing: false };

		Module.eryxMusic = M;
		if (!M.ctx) {
			M.failed = true;
			return;
		}
		M.gain = M.ctx.createGain();
		M.gain.gain.value = 1;
		M.gain.connect(M.ctx.destination);
		M.start = function(at) {
			M.src = M.ctx.createBufferSource();
			M.src.buffer = M.buf;
			M.src.connect(M.gain);
			M.t0 = M.ctx.currentTime;
			M.off = at;
			M.src.start(0, at);
			M.playing = true;
		};
		M.ctx.decodeAudioData(HEAPU8.slice(p, p + n).buffer, function(b) {
			M.buf = b;
			if (M.want >= 0 && M.want < b.duration) {
				M.start(M.want);
			}
		}, function() {
			M.failed = true;
		});
	},

	music_web_state: function() {
		var M = Module.eryxMusic;

		return !M || M.failed || M.playing ? 1 : 0;
	},

	music_web_play: function(at) {
		var M = Module.eryxMusic;

		if (!M || !M.ctx || M.failed) {
			return 0;
		}
		if (M.src) {
			return 1;
		}
		if (!M.buf) {
			M.want = at;
			return 1;
		}
		if (at >= M.buf.duration) {
			return 0;
		}
		M.start(at);
		return 1;
	},

	music_web_close: function() {
		var M = Module.eryxMusic;

		if (M && M.src) {
			M.src.stop();
			M.src.disconnect();
			M.src = null;
		}
		if (M) {
			M.want = -1;
		}
	},

	music_web_volume: function(v) {
		var M = Module.eryxMusic;

		if (M && M.gain) {
			M.gain.gain.value = v;
		}
	},

	music_web_pause: function(on) {
		var M = Module.eryxMusic;

		if (!M || !M.ctx) {
			return;
		}
		if (on) {
			M.ctx.suspend();
		} else {
			M.ctx.resume();
		}
	},

	music_web_seek: function(at) {
		var M = Module.eryxMusic;

		if (!M || !M.ctx || !M.buf || !M.src || at >= M.buf.duration) {
			return;
		}
		M.src.stop();
		M.src.disconnect();
		M.start(at < 0 ? 0 : at);
	}
});
