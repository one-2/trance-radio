// SPDX-License-Identifier: GPL-3.0-or-later
// The radio's audio as a MediaSource stream: uncompressed (verbatim) FLAC frames in fragmented MP4. MediaSource
// takes no PCM or WAV, and this needs no encoder. 48000 Hz, stereo, 16 bit; one frame of 4096 samples a fragment.
const FlacMp4 = (() => {
  const RATE = 48000, FRAMES = 4096;
  const TYPE = 'audio/mp4; codecs="flac"';
  const u16 = (v) => [(v >>> 8) & 255, v & 255];
  const u32 = (v) => [...u16(v >>> 16), ...u16(v)];
  const u64 = (v) => [...u32(Math.floor(v / 2 ** 32)), ...u32(v >>> 0)];
  const text = (s) => Array.from(s, (c) => c.charCodeAt(0));
  const zero = (n) => new Array(n).fill(0);
  const box = (name, ...parts) => {
    const body = parts.flat();
    return [...u32(body.length + 8), ...text(name), ...body];
  };
  const full = (name, version, flags, ...parts) => box(name, [version, ...u32(flags).slice(1)], ...parts);
  const MATRIX = [...u32(0x10000), ...zero(12), ...u32(0x10000), ...zero(12), ...u32(0x40000000)];

  // STREAMINFO: block size, frame sizes unknown, rate, channels, bits, length and MD5 unknown.
  const info = [...u16(FRAMES), ...u16(FRAMES), ...zero(6),
    ...u32(((RATE << 12) | (1 << 9) | (15 << 4)) >>> 0), ...zero(4), ...zero(16)];
  // The first segment of a stream: what follows is.
  const init = () => {
    const entry = box('fLaC', zero(6), u16(1), zero(8), u16(2), u16(16), zero(4), u32((RATE * 65536) >>> 0),
      full('dfLa', 0, 0, [0x80, 0, 0, info.length], info));
    const stbl = box('stbl', full('stsd', 0, 0, u32(1), entry), full('stts', 0, 0, u32(0)),
      full('stsc', 0, 0, u32(0)), full('stsz', 0, 0, u32(0), u32(0)), full('stco', 0, 0, u32(0)));
    const minf = box('minf', full('smhd', 0, 0, zero(4)),
      box('dinf', full('dref', 0, 0, u32(1), full('url ', 0, 1))), stbl);
    const mdia = box('mdia', full('mdhd', 0, 0, zero(8), u32(RATE), u32(0), u16(0x55c4), u16(0)),
      full('hdlr', 0, 0, u32(0), text('soun'), zero(12), [0]), minf);
    const tkhd = full('tkhd', 0, 3, zero(8), u32(1), zero(4), u32(0), zero(8), zero(4), u16(0x100), u16(0),
      MATRIX, zero(8));
    const moov = box('moov',
      full('mvhd', 0, 0, zero(8), u32(RATE), u32(0), u32(0x10000), u16(0x100), zero(10), MATRIX, zero(24), u32(2)),
      box('trak', tkhd, mdia),
      box('mvex', full('trex', 0, 0, u32(1), u32(1), u32(0), u32(0), u32(0))));
    return new Uint8Array([...box('ftyp', text('iso5'), u32(0), text('iso5'), text('dash')), ...moov]);
  };

  const crcTable = (bits, poly) => Array.from({ length: 256 }, (_, i) => {
    let c = i << (bits - 8);
    for (let k = 0; k < 8; k++) c = (c & (1 << (bits - 1)) ? (c << 1) ^ poly : c << 1) & ((1 << bits) - 1);
    return c;
  });
  const CRC8 = crcTable(8, 0x07), CRC16 = crcTable(16, 0x8005);
  // The frame number, coded like UTF-8.
  const coded = (v) => {
    if (v < 128) return [v];
    const tail = [];
    let room = 32;                     // what still fits the first byte
    while (v >= room * 2 || !tail.length) {
      tail.unshift(0x80 | (v % 64));
      v = Math.floor(v / 64);
      if (v < room) break;
      room /= 2;
    }
    return [((0xff << (7 - tail.length)) & 255) | v, ...tail];
  };

  // `audio`: 4096 interleaved stereo floats. `number`: counts the frames. `at`: the fragment's first sample on
  // the stream's clock.
  const segment = (audio, number, at) => {
    const head = [0xff, 0xf8, 0xca, 0x18, ...coded(number)];
    head.push(head.reduce((c, b) => CRC8[c ^ b], 0));
    const size = head.length + 2 * (1 + FRAMES * 2) + 2;
    const moof = (offset) => box('moof', full('mfhd', 0, 0, u32(number + 1)),
      box('traf', full('tfhd', 0, 0x020000, u32(1)), full('tfdt', 1, 0, u64(at)),
        full('trun', 0, 0x000301, u32(1), u32(offset), u32(FRAMES), u32(size))));
    const front = moof(moof(0).length + 8);
    const out = new Uint8Array(front.length + 8 + size);
    out.set(front);
    out.set([...u32(size + 8), ...text('mdat')], front.length);
    const start = front.length + 8;
    out.set(head, start);
    let p = start + head.length;
    for (let channel = 0; channel < 2; channel++) {
      out[p++] = 0x02;                 // a verbatim subframe
      for (let i = 0; i < FRAMES; i++) {
        const v = Math.max(-32768, Math.min(Math.round(audio[i * 2 + channel] * 32767), 32767));
        out[p++] = (v >> 8) & 255;
        out[p++] = v & 255;
      }
    }
    let crc = 0;
    for (let i = start; i < p; i++) crc = ((crc << 8) ^ CRC16[(crc >> 8) ^ out[i]]) & 0xffff;
    out[p++] = crc >> 8;
    out[p] = crc & 255;
    return out;
  };

  return { TYPE, RATE, FRAMES, init, segment };
})();
if (typeof module !== 'undefined') module.exports = FlacMp4;   // tests/test_flac_mp4.js
