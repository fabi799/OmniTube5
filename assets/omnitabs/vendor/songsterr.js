/**
 * Songsterr JSON -> alphaTab Score Converter
 *
 * Adapted from the MIT-licensed Songsterr converter design of `nparbs/tabplayer`
 * (`public/songsterr.js`), preserving its exact conversion invariants:
 *   1. Create all MasterBars before any Track.
 *   2. Allocate MIDI channels 0-15 skipping channel 9; reuse when > 7 melodic tracks.
 *   3. Call `score.finish(settings)` BEFORE inserting `AutomationType.Instrument`.
 *   4. Invert strings: `note.string = strings - sn.string`.
 *   5. `displayTranspositionPitch = -12` on guitar and bass tracks.
 *   6. Measure without voices -> synthetic rest `{ rest: true, type: 1 }`.
 *   7. Percussion: `isPercussion = true`, `showTablature = false`, `fret -> percussionArticulation`.
 */
(function () {
    'use strict';

    // 7 non-percussion MIDI channel pairs skipping channel 9
    const MELODIC_CHANNEL_PAIRS = [
        [0, 1],
        [2, 3],
        [4, 5],
        [6, 7],
        [8, 10],
        [11, 12],
        [13, 14]
    ];

    const TUPLET_DENOMINATORS = {
        3: 2,
        5: 4,
        6: 4,
        7: 4,
        9: 8,
        10: 8,
        11: 8,
        12: 8,
        13: 8
    };

    function mapDuration(alphaTab, beatObj) {
        const D = alphaTab.model.Duration;
        let t = beatObj && typeof beatObj.type === 'number' ? beatObj.type : 0;

        // Fallback if Songsterr provides fractional duration [num, den]
        if (!t && beatObj && Array.isArray(beatObj.duration) && beatObj.duration.length === 2) {
            const num = beatObj.duration[0];
            const den = beatObj.duration[1];
            if (num > 0 && den > 0) {
                const ratio = den / num;
                if (ratio <= 1.2) t = 1;
                else if (ratio <= 2.4) t = 2;
                else if (ratio <= 4.8) t = 4;
                else if (ratio <= 9.6) t = 8;
                else if (ratio <= 19.2) t = 16;
                else if (ratio <= 38.4) t = 32;
                else t = 64;
            }
        }

        switch (t) {
            case 1: return D.Whole;
            case 2: return D.Half;
            case 4: return D.Quarter;
            case 8: return D.Eighth;
            case 16: return D.Sixteenth;
            case 32: return D.ThirtySecond;
            case 64: return D.SixtyFourth;
            default: return D.Quarter;
        }
    }

    function mapDynamic(alphaTab, velocity) {
        const DV = alphaTab.model.DynamicValue;
        if (!velocity) return null;
        if (typeof velocity === 'string') {
            switch (velocity.toLowerCase()) {
                case 'ppp': return DV.PPP;
                case 'pp': return DV.PP;
                case 'p': return DV.P;
                case 'mp': return DV.MP;
                case 'mf': return DV.MF;
                case 'f': return DV.F;
                case 'ff': return DV.FF;
                case 'fff': return DV.FFF;
                default: return null;
            }
        }
        return null;
    }

    function mapTripletFeel(alphaTab, feel) {
        const TF = alphaTab.model.TripletFeel;
        if (!feel || typeof feel !== 'string') return TF.NoTripletFeel;
        switch (feel.toLowerCase()) {
            case '8th': return TF.Triplet8th;
            case '16th': return TF.Triplet16th;
            case 'dotted8th': return TF.Dotted8th;
            case 'dotted16th': return TF.Dotted16th;
            case 'scottish8th': return TF.Scottish8th;
            case 'scottish16th': return TF.Scottish16th;
            default: return TF.NoTripletFeel;
        }
    }

    function isPercussionTrack(metaTrack, trackJson) {
        if (trackJson && trackJson.isPercussion) return true;
        if (metaTrack && metaTrack.isPercussion) return true;
        const instId = (trackJson && typeof trackJson.instrumentId === 'number')
            ? trackJson.instrumentId
            : (metaTrack && typeof metaTrack.instrumentId === 'number' ? metaTrack.instrumentId : 0);
        if (instId === 1024) return true;
        const inst = String((trackJson && trackJson.instrument) || (metaTrack && metaTrack.instrument) || '').toLowerCase();
        const name = String((trackJson && trackJson.name) || (metaTrack && metaTrack.name) || '').toLowerCase();
        return inst.includes('drum') || inst.includes('percussion') || name.includes('drum');
    }

    function isGuitarOrBass(metaTrack, trackJson, isPerc) {
        if (isPerc) return false;
        const instId = (trackJson && typeof trackJson.instrumentId === 'number')
            ? trackJson.instrumentId
            : (metaTrack && typeof metaTrack.instrumentId === 'number' ? metaTrack.instrumentId : -1);
        // GM Guitar (24-31) and Bass (32-39)
        if (instId >= 24 && instId <= 39) return true;
        const inst = String((trackJson && trackJson.instrument) || (metaTrack && metaTrack.instrument) || '').toLowerCase();
        return inst.includes('guitar') || inst.includes('bass');
    }

    function parseAlternateEndingMask(val) {
        if (Array.isArray(val)) {
            let mask = 0;
            for (const n of val) {
                const k = Number(n);
                if (k >= 1 && k <= 8) mask |= (1 << (k - 1));
            }
            return mask;
        }
        if (typeof val === 'number' && val > 0) {
            return val & 0xff;
        }
        return 0;
    }

    function applyHarmonic(alphaTab, note, harmonic) {
        const H = alphaTab.model.HarmonicType;
        if (!harmonic) return;
        const h = typeof harmonic === 'string' ? harmonic.toLowerCase() : '';
        if (h === 'natural' || harmonic === true) {
            note.harmonicType = H.Natural;
        } else if (h === 'artificial') {
            note.harmonicType = H.Artificial;
        } else if (h === 'pinch') {
            note.harmonicType = H.Pinch;
        } else if (h === 'tap') {
            note.harmonicType = H.Tap;
        } else if (h === 'semi') {
            note.harmonicType = H.Semi;
        } else if (h === 'feedback') {
            note.harmonicType = H.Feedback;
        }
    }

    function applySlide(alphaTab, note, slide) {
        const SI = alphaTab.model.SlideInType;
        const SO = alphaTab.model.SlideOutType;
        if (!slide) return;
        const s = typeof slide === 'string' ? slide.toLowerCase() : '';
        switch (s) {
            case 'shift':
                note.slideOutType = SO.Shift;
                break;
            case 'legato':
                note.slideOutType = SO.Legato;
                break;
            case 'outdown':
            case 'downwards':
                note.slideOutType = SO.OutDown;
                break;
            case 'outup':
            case 'upwards':
                note.slideOutType = SO.OutUp;
                break;
            case 'below':
            case 'intofrombelow':
                note.slideInType = SI.IntoFromBelow;
                break;
            case 'above':
            case 'intofromabove':
                note.slideInType = SI.IntoFromAbove;
                break;
            default:
                break;
        }
    }

    function applyBend(alphaTab, note, bend) {
        if (!bend) return;
        const points = Array.isArray(bend.points) ? bend.points : (Array.isArray(bend) ? bend : null);
        if (!points || points.length === 0) {
            if (typeof bend === 'object' && typeof bend.tone === 'number' && bend.tone > 0) {
                const value = Math.max(0, Math.min(12, Math.round(bend.tone / 25)));
                note.addBendPoint(new alphaTab.model.BendPoint(0, 0));
                note.addBendPoint(new alphaTab.model.BendPoint(30, value));
                note.addBendPoint(new alphaTab.model.BendPoint(60, value));
            }
            return;
        }

        for (const p of points) {
            if (!p || typeof p !== 'object') continue;
            // Songsterr bend position: 0..60 (or 0..100); tone: in 100-cents (100 = 1 full step = 4 quarter-tones)
            const rawPos = typeof p.position === 'number' ? p.position : 0;
            const offset = rawPos > 60 ? Math.round((rawPos / 100) * 60) : Math.round(rawPos);
            const rawTone = typeof p.tone === 'number' ? p.tone : 0;
            // In Songsterr JSON, tone=100 is 1 full step (4 quarter-tones in alphaTab BendPoint.value)
            const value = Math.max(0, Math.min(12, Math.round(rawTone / 25)));
            note.addBendPoint(new alphaTab.model.BendPoint(Math.max(0, Math.min(60, offset)), value));
        }
    }

    function mapTremoloDuration(alphaTab, trem) {
        const D = alphaTab.model.Duration;
        if (!trem) return null;
        if (typeof trem === 'number') {
            if (trem <= 8) return D.Eighth;
            if (trem <= 16) return D.Sixteenth;
            return D.ThirtySecond;
        }
        if (typeof trem === 'string') {
            const s = trem.toLowerCase();
            if (s.includes('8')) return D.Eighth;
            if (s.includes('16')) return D.Sixteenth;
            if (s.includes('32')) return D.ThirtySecond;
        }
        return null;
    }

    function normalizePercussionArticulation(fret) {
        const f = Number(fret);
        if (!Number.isFinite(f) || f < 0) return 38; // default Snare
        return Math.max(0, Math.min(127, Math.round(f)));
    }

    function convertToScore(meta, rawTrackJsons, alphaTab) {
        if (!alphaTab || !alphaTab.model) {
            throw new Error('alphaTab library not loaded');
        }

        const trackJsons = (rawTrackJsons || []).map((item) =>
            typeof item === 'string' ? JSON.parse(item) : item
        );
        if (trackJsons.length === 0) {
            throw new Error('No track JSONs provided');
        }

        const score = new alphaTab.model.Score();
        score.title = (meta && meta.title) || 'Untitled';
        score.artist = (meta && meta.artist) || '';
        score.tab = 'OmniTabs (Songsterr)';

        // ------------------------------------------------------------------
        // RULE 1: Create ALL MasterBars before any Track
        // ------------------------------------------------------------------
        let numMeasures = 0;
        for (const tj of trackJsons) {
            if (tj && Array.isArray(tj.measures) && tj.measures.length > numMeasures) {
                numMeasures = tj.measures.length;
            }
        }
        if (numMeasures === 0) {
            throw new Error('Song has 0 measures');
        }

        // Collect global tempo automations from the first track that defines them
        const tempoByMeasure = new Map();
        let initialTempo = 120;
        let foundInitialTempo = false;

        for (const tj of trackJsons) {
            const tempos = tj && tj.automations && Array.isArray(tj.automations.tempo)
                ? tj.automations.tempo
                : [];
            if (tempos.length > 0) {
                for (const tp of tempos) {
                    const mIdx = typeof tp.measure === 'number' ? tp.measure : 0;
                    const bpm = Number(tp.bpm);
                    if (!Number.isFinite(bpm) || bpm <= 0) continue;
                    const clampedBpm = Math.max(20, Math.min(400, Math.round(bpm)));
                    if (!foundInitialTempo && mIdx === 0) {
                        initialTempo = clampedBpm;
                        foundInitialTempo = true;
                    }
                    if (!tempoByMeasure.has(mIdx)) tempoByMeasure.set(mIdx, []);
                    tempoByMeasure.get(mIdx).push({
                        bpm: clampedBpm,
                        position: typeof tp.position === 'number' ? Math.max(0, Math.min(1, tp.position)) : 0,
                        linear: !!tp.linear
                    });
                }
                break;
            }
        }

        // In alphaTab 1.9+, score.tempo is a read-only getter derived from masterBars[0].tempoAutomations.

        let curSigNum = 4;
        let curSigDen = 4;

        for (let m = 0; m < numMeasures; m++) {
            const mb = new alphaTab.model.MasterBar();

            // Merge global measure attributes across tracks (usually identical on track 0)
            let sig = null;
            let repeatStart = false;
            let repeatCount = 0;
            let altEnding = 0;
            let markerText = '';
            let doubleBar = false;
            let tripletFeel = null;

            for (const tj of trackJsons) {
                const sm = tj && tj.measures && tj.measures[m];
                if (!sm) continue;
                if (!sig && Array.isArray(sm.signature) && sm.signature.length === 2) sig = sm.signature;
                if (sm.repeatStart) repeatStart = true;
                if (typeof sm.repeat === 'number' && sm.repeat > repeatCount) repeatCount = sm.repeat;
                if (!altEnding && sm.alternateEnding) altEnding = parseAlternateEndingMask(sm.alternateEnding);
                if (!markerText && sm.marker) {
                    markerText = typeof sm.marker === 'string' ? sm.marker : (sm.marker.text || '');
                }
                if (sm.doubleBarline) doubleBar = true;
                if (!tripletFeel && sm.tripletFeel) tripletFeel = sm.tripletFeel;
            }

            if (sig) {
                const n = Number(sig[0]);
                const d = Number(sig[1]);
                if (n > 0 && d > 0) {
                    curSigNum = Math.min(32, Math.round(n));
                    curSigDen = Math.min(32, Math.round(d));
                }
            }
            mb.timeSignatureNumerator = curSigNum;
            mb.timeSignatureDenominator = curSigDen;
            mb.isRepeatStart = repeatStart;
            if (repeatCount > 1) mb.repeatCount = repeatCount;
            if (altEnding > 0) mb.alternateEndings = altEnding;
            if (doubleBar) mb.isDoubleBar = true;
            if (tripletFeel) mb.tripletFeel = mapTripletFeel(alphaTab, tripletFeel);

            if (markerText) {
                const sec = new alphaTab.model.Section();
                sec.text = markerText;
                mb.section = sec;
            }

            const barTempos = tempoByMeasure.get(m);
            if (barTempos) {
                for (const tp of barTempos) {
                    const auto = new alphaTab.model.Automation();
                    auto.type = alphaTab.model.AutomationType.Tempo;
                    auto.value = tp.bpm;
                    auto.ratioPosition = tp.position;
                    auto.isLinear = tp.linear;
                    mb.tempoAutomations.push(auto);
                }
            } else if (m === 0) {
                const auto = new alphaTab.model.Automation();
                auto.type = alphaTab.model.AutomationType.Tempo;
                auto.value = initialTempo;
                auto.ratioPosition = 0;
                mb.tempoAutomations.push(auto);
            }

            score.addMasterBar(mb);
        }

        // ------------------------------------------------------------------
        // RULE 2: Tracks + MIDI channels 0-15 skipping 9 (reuse if > 7 melodic)
        // ------------------------------------------------------------------
        const metaTracks = (meta && Array.isArray(meta.tracks)) ? meta.tracks : [];
        let melodicChannelIndex = 0;
        const deferredInstrumentAutomations = []; // Applied AFTER score.finish(settings) (Rule 3)

        for (let tIdx = 0; tIdx < trackJsons.length; tIdx++) {
            const tj = trackJsons[tIdx] || {};
            const mt = metaTracks[tIdx] || {};
            const isPerc = isPercussionTrack(mt, tj);

            const track = new alphaTab.model.Track();
            track.ensureStaveCount(1);
            track.name = tj.name || mt.name || tj.instrument || mt.instrument || `Track ${tIdx + 1}`;
            track.shortName = track.name.slice(0, 10);

            if (isPerc) {
                track.playbackInfo.primaryChannel = 9;
                track.playbackInfo.secondaryChannel = 9;
                track.playbackInfo.program = 0;
            } else {
                const pair = MELODIC_CHANNEL_PAIRS[melodicChannelIndex % MELODIC_CHANNEL_PAIRS.length];
                melodicChannelIndex++;
                track.playbackInfo.primaryChannel = pair[0];
                track.playbackInfo.secondaryChannel = pair[1];
                const rawProg = typeof tj.instrumentId === 'number'
                    ? tj.instrumentId
                    : (typeof mt.instrumentId === 'number' ? mt.instrumentId : 25);
                track.playbackInfo.program = Math.max(0, Math.min(127, rawProg));
            }

            const vol = typeof tj.volume === 'number' ? tj.volume : 1.0;
            track.playbackInfo.volume = Math.max(0, Math.min(16, Math.round(vol * 15)));
            const bal = typeof tj.balance === 'number'
                ? Math.max(0, Math.min(16, Math.round(tj.balance)))
                : 8;
            track.playbackInfo.balance = bal;

            const staff = track.staves[0];
            let stringsCount = 6;

            if (isPerc) {
                // RULE 7: Percussion
                staff.isPercussion = true;
                staff.showTablature = false;
                staff.showStandardNotation = true;
            } else {
                const rawTuning = Array.isArray(tj.tuning) && tj.tuning.length > 0
                    ? tj.tuning
                    : (Array.isArray(mt.tuning) && mt.tuning.length > 0 ? mt.tuning : null);

                if (rawTuning) {
                    const tuning = rawTuning.map((n) => Math.max(12, Math.min(108, Math.round(Number(n) || 40))));
                    stringsCount = tuning.length;
                    staff.stringTuning.tunings = tuning;
                    staff.showTablature = true;
                    staff.showStandardNotation = true;
                } else {
                    staff.showTablature = false;
                    staff.showStandardNotation = true;
                }

                if (typeof tj.capo === 'number' && tj.capo > 0) {
                    staff.capo = Math.min(24, Math.round(tj.capo));
                }

                // RULE 5: displayTranspositionPitch = -12 on guitar and bass
                if (isGuitarOrBass(mt, tj, isPerc)) {
                    staff.displayTranspositionPitch = -12;
                }
            }

            // Collect instrument automations to insert AFTER score.finish (Rule 3)
            if (tj.automations && Array.isArray(tj.automations.instrument)) {
                for (const ia of tj.automations.instrument) {
                    if (ia && typeof ia.measure === 'number' && typeof ia.instrumentId === 'number') {
                        deferredInstrumentAutomations.push({
                            trackIndex: tIdx,
                            measure: ia.measure,
                            position: typeof ia.position === 'number' ? ia.position : 0,
                            program: Math.max(0, Math.min(127, Math.round(ia.instrumentId)))
                        });
                    }
                }
            }

            // Build Bars -> Voices -> Beats -> Notes
            // Ensure every bar in the staff has the same voice count so alphaTab's
            // cross-bar Voice.finish() lookups (`nextBar.voices[voiceIndex]`) never hit undefined.
            const srcMeasures = Array.isArray(tj.measures) ? tj.measures : [];
            let maxVoices = 1;
            for (let m = 0; m < numMeasures; m++) {
                const sm = srcMeasures[m];
                if (sm && Array.isArray(sm.voices) && sm.voices.length > maxVoices) {
                    maxVoices = sm.voices.length;
                }
            }

            for (let m = 0; m < numMeasures; m++) {
                const sm = srcMeasures[m] || {};
                const bar = new alphaTab.model.Bar();
                if (isPerc) {
                    bar.clef = alphaTab.model.Clef.Neutral;
                } else if (stringsCount <= 5 && isGuitarOrBass(mt, tj, false) &&
                           String(tj.instrument || mt.instrument || '').toLowerCase().includes('bass')) {
                    bar.clef = alphaTab.model.Clef.F4;
                }

                // RULE 6: Measure without voices -> synthetic rest { rest: true, type: 1 }
                const rawVoices = Array.isArray(sm.voices) ? sm.voices : [];
                for (let vIdx = 0; vIdx < maxVoices; vIdx++) {
                    const sv = rawVoices[vIdx];
                    const voice = new alphaTab.model.Voice();
                    const hasBeats = sv && Array.isArray(sv.beats) && sv.beats.length > 0;
                    const srcBeats = hasBeats ? sv.beats : [{ rest: true, type: 1 }];

                    for (let bIdx = 0; bIdx < srcBeats.length; bIdx++) {
                        const sb = srcBeats[bIdx] || { rest: true, type: 1 };
                        const beat = new alphaTab.model.Beat();
                        beat.duration = mapDuration(alphaTab, sb);

                        if (typeof sb.dots === 'number' && sb.dots > 0) {
                            beat.dots = Math.min(2, Math.round(sb.dots));
                        }

                        if (typeof sb.tuplet === 'number' && sb.tuplet > 1) {
                            beat.tupletNumerator = Math.round(sb.tuplet);
                            beat.tupletDenominator = TUPLET_DENOMINATORS[beat.tupletNumerator] || 2;
                        }

                        if (sb.letRing) beat.isLetRing = true;
                        if (sb.palmMute) beat.isPalmMute = true;
                        if (sb.slap) beat.slap = true;
                        if (sb.pop) beat.pop = true;
                        if (sb.tap) beat.tap = true;
                        if (sb.vibrato) beat.vibrato = alphaTab.model.VibratoType.Slight;
                        if (sb.wideVibrato) beat.vibrato = alphaTab.model.VibratoType.Wide;

                        if (alphaTab.model.GraceType && sb.grace) {
                            const g = typeof sb.grace === 'string' ? sb.grace.toLowerCase() : '';
                            if (g === 'on') beat.graceType = alphaTab.model.GraceType.OnBeat;
                            else beat.graceType = alphaTab.model.GraceType.BeforeBeat;
                        }

                        if (alphaTab.model.BrushType) {
                            if (sb.upStroke || sb.brush === 'up')
                                beat.brushType = alphaTab.model.BrushType.BrushUp;
                            else if (sb.downStroke || sb.brush === 'down')
                                beat.brushType = alphaTab.model.BrushType.BrushDown;
                            else if (sb.arpeggio === 'up')
                                beat.brushType = alphaTab.model.BrushType.ArpeggioUp;
                            else if (sb.arpeggio === 'down')
                                beat.brushType = alphaTab.model.BrushType.ArpeggioDown;
                        }

                        if (alphaTab.model.PickStroke && sb.pickStroke) {
                            const ps = String(sb.pickStroke).toLowerCase();
                            if (ps === 'up') beat.pickStroke = alphaTab.model.PickStroke.Up;
                            else if (ps === 'down') beat.pickStroke = alphaTab.model.PickStroke.Down;
                        }

                        if (sb.tremolo) {
                            const tremDur = mapTremoloDuration(alphaTab, sb.tremolo);
                            if (tremDur !== null) beat.tremoloSpeed = tremDur;
                        }

                        if (typeof sb.lyrics === 'string' && sb.lyrics.length > 0) {
                            beat.lyrics = [sb.lyrics];
                        }

                        const dyn = mapDynamic(alphaTab, sb.velocity);
                        if (dyn !== null) beat.dynamics = dyn;

                        if (sb.text) {
                            beat.text = typeof sb.text === 'string' ? sb.text : (sb.text.text || '');
                        }
                        if (sb.chord && typeof sb.chord === 'object' && sb.chord.text) {
                            beat.text = beat.text ? `${beat.text} (${sb.chord.text})` : sb.chord.text;
                        } else if (typeof sb.chord === 'string' && sb.chord) {
                            beat.text = beat.text ? `${beat.text} (${sb.chord})` : sb.chord;
                        }

                        const isRest = !!sb.rest || !Array.isArray(sb.notes) || sb.notes.length === 0;
                        if (!isRest) {
                            for (const sn of sb.notes) {
                                if (!sn || sn.rest) continue;
                                const note = new alphaTab.model.Note();

                                if (isPerc) {
                                    // RULE 7: Percussion fret -> percussionArticulation
                                    note.percussionArticulation = normalizePercussionArticulation(sn.fret);
                                } else {
                                    // RULE 4: Invert strings: note.string = strings - sn.string
                                    const rawStr = typeof sn.string === 'number' ? Math.round(sn.string) : 0;
                                    const inverted = stringsCount - rawStr;
                                    note.string = Math.max(1, Math.min(stringsCount, inverted));
                                    const rawFret = typeof sn.fret === 'number' ? Math.round(sn.fret) : 0;
                                    note.fret = Math.max(0, Math.min(36, rawFret));
                                }

                                if (sn.tie) note.isTieDestination = true;
                                if (sn.dead) note.isDead = true;
                                if (sn.ghost) note.isGhost = true;
                                if (sn.hp) note.isHammerPullOrigin = true;
                                if (sn.palmMute) note.isPalmMute = true;
                                if (sn.letRing) note.isLetRing = true;
                                if (sn.staccato) note.isStaccato = true;
                                if (sn.vibrato) note.vibrato = alphaTab.model.VibratoType.Slight;
                                if (sn.wideVibrato) note.vibrato = alphaTab.model.VibratoType.Wide;

                                if (sn.accentuated === true || sn.accentuated === 1) {
                                    note.accentuated = alphaTab.model.AccentuationType.Normal;
                                } else if (sn.accentuated === 2 || sn.accentuated === 'heavy') {
                                    note.accentuated = alphaTab.model.AccentuationType.Heavy;
                                }

                                applyHarmonic(alphaTab, note, sn.harmonic);
                                applySlide(alphaTab, note, sn.slide);
                                if (!isPerc) applyBend(alphaTab, note, sn.bend);

                                beat.addNote(note);
                            }
                        }

                        voice.addBeat(beat);
                    }
                    bar.addVoice(voice);
                }

                staff.addBar(bar);
            }

            score.addTrack(track);
        }

        // ------------------------------------------------------------------
        // RULE 3: score.finish(settings) BEFORE inserting AutomationType.Instrument
        // ------------------------------------------------------------------
        const settings = new alphaTab.Settings();
        score.finish(settings);

        for (const ia of deferredInstrumentAutomations) {
            const track = score.tracks[ia.trackIndex];
            if (!track || !track.staves[0]) continue;
            const bar = track.staves[0].bars[ia.measure];
            if (!bar || !bar.voices[0] || !bar.voices[0].beats.length) continue;

            // Locate beat closest to ratio position using computed playbackStart
            const beats = bar.voices[0].beats;
            const ratio = Math.max(0, Math.min(1, ia.position));
            let targetBeat = beats[0];
            if (beats.length > 1) {
                const firstStart = typeof beats[0].playbackStart === 'number' ? beats[0].playbackStart : 0;
                const lastBeat = beats[beats.length - 1];
                const lastEnd = (typeof lastBeat.playbackStart === 'number' ? lastBeat.playbackStart : 0)
                              + (typeof lastBeat.playbackDuration === 'number' ? lastBeat.playbackDuration : 0);
                const barDur = Math.max(1, lastEnd - firstStart);
                const targetTick = firstStart + ratio * barDur;
                let bestDist = Infinity;
                for (const b of beats) {
                    const bStart = typeof b.playbackStart === 'number' ? b.playbackStart : firstStart;
                    const dist = Math.abs(bStart - targetTick);
                    if (dist < bestDist) {
                        bestDist = dist;
                        targetBeat = b;
                    }
                }
            }
            const auto = new alphaTab.model.Automation();
            auto.type = alphaTab.model.AutomationType.Instrument;
            auto.value = ia.program;
            auto.ratioPosition = ratio;
            targetBeat.automations.push(auto);
        }

        return score;
    }

    function exportToGp(score, alphaTab) {
        const exporter = new alphaTab.exporter.Gp7Exporter();
        const settings = new alphaTab.Settings();
        return exporter.export(score, settings);
    }

    window.SongsterrConverter = Object.freeze({
        convertToScore,
        exportToGp
    });
})();
