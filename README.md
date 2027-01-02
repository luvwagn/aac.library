# ambaac.library

AAC (AAC-LC, HE-AAC v1 and v2) in MP4/M4A files or ADTS streams, decoded
by the 680x0 itself to 16-bit PCM, for Ambiance where there is no ZZ9000
to decode it on its ARM. Made for fast 68k systems (an emulator's JIT, a
PiStorm with Emu68); a real 68060 at 50 MHz is not expected to keep up,
and Ambiance times it at each start before offering AAC (src/aac68k.c).

| Library | Build | For |
|---|---|---|
| `ambaac.library` | FAAD2's fixed point, `-m68020` | 68020 and up, no FPU |
| `ambaacfpu.library` | libfaad3 (FAAC's decoder, floating point), `-m68040 -mtune=68060 -m68881` | a 68040 or 68060 with its FPU (or an emulator's) |

The interface is `include/libraries/ambaac.h` and `aac_lib.sfd`:
`AacOpen` (a file by name, or the program's hook for its bytes),
`AacRead` (interleaved 16-bit frames, stereo or mono), `AacSeek` (by
milliseconds) and `AacClose`. The decoder runs on each stream's own
48 KB stack.

- `third_party/faad3`: libfaad3, the decoder in FAAC
  (github.com/FreewareAdvancedAudio/faac, d5dba25, 1 Jan 2027), LGPL-2.1-or-later
  (`COPYING`), for `ambaacfpu.library`: AAC-LC, HE-AAC v1 and v2 (its USAC
  and DAB are left out). FAAD2 2.12 is itself now a shim over it. Only the
  files the decoder needs are here. Three changes, marked in the files:
  - `faad_internal.h`, `bits.c`: `bits_skip`, once per Huffman codeword,
    has a 32-bit fast path (its 64-bit arithmetic is slow on any 32-bit
    CPU);
  - `huffman.c`, `dequant.c`, `stereo.c`: PNS and intensity stereo read
    2^(q/4) from the scalefactor table instead of calling `powf` per band;
  - `decoder.c`, `include/faad3.h`: `faad_decoder_set_core_rate()`, HE-AAC
    at the core rate, as FAAD2's `dontUpSampleImplicitSBR` (it halves the
    output; it saves no time, as libfaad3 still runs the whole SBR).

  `src/faad3_neaac.c` gives `aac.c` the part of FAAD2's `NeAACDec*`
  interface it uses, over libfaad3: the first frame gives no samples and
  more than two channels are downmixed, as FAAD2 did, so positions and
  seeks are unchanged. Only the 5.1 downmix's levels differ (libfaad3
  scales it so it cannot clip).

  On Brian's A3000 (68060 at 100 MHz) libfaad3 decodes 30 s of 44.1 kHz
  stereo in 9.0 s against the tuned FAAD2's 11.5, HE-AAC v1 in 25.5 s
  against 27.4 (v2: 28.8 against 27.4). 240 damaged files (cut, hit,
  overwritten) decoded under AddressSanitizer and UBSan without a fault.
- `third_party/faad2`: FAAD2 2.11.2 (673a22a), GPL-2.0-or-later, for
  `ambaac.library` (its fixed point). Its
  asserts are left out (`NDEBUG`) and `ps_dec.c`'s one `fprintf` is a
  stub: the library has no stdio. Three changes make it faster on a
  68040/68060, each giving the same samples as before (checked bit for bit
  on the host and on a real 68060). FAAD2 itself is now a shim over FAAC's
  libfaad3, so they have no upstream to go to:
  - `common.h`: `lrintf` as one `FMOVE.L` where GCC targets a 68881-class
    FPU (libnix's is integer code, and `output.c` calls it once a sample);
  - `common.h`, `pns.c`, `is.c`: `faad_pow2_q4()`, 2^(q/4) from a table
    and an exact power of two (the same double as `pow`), in place of
    `pow`, whose log and exp a 68040/68060 emulates in software, called for
    every PNS and intensity stereo band;
  - `filtbank.c`: `ifilter_bank`'s `transf_buf` is no longer cleared
    (`= {0}`): the IMDCT writes all of it first.

  And the FPU library is built `-mtune=68060`: GCC's `-m68040` clipped every
  output sample with an FScc, which the 68060 does not have and emulates in
  68060.library (45% of the decode). `-mtune=68060` is still 68040 code.

  On Brian's A3000 (68060 at 100 MHz, 1 Jan 2027) the library decodes
  30 s of 44.1 kHz stereo at 128 kbit/s in 10.8 s, 2.8 times real time
  (21.9 s before), and HE-AAC at about 1.1 times (0.77 before).
- `src/aac.c`, `mp4.c`, `io.c`, `io.h`, `mp4.h`, `track.h`: ambaudio's track
  reader (github.com/luvwagn/aarambaudio, 7bc24c5), MIT. Its AAR file calls
  are answered by `src/ambaac.c` (`src/port/aar/app.h`); `aac.c`'s one
  change is the switch for HE-AAC at its core rate (`AACF_SBR_CORE`).
- `src/libinit.c`, `libinit.h`, `stack.s`: as ambmpega.library's.

Its home is github.com/luvwagn/aac.library; Ambiance has it as a
submodule in `extras/aac68k`.

`make` builds both; `make lha` makes `build/ambaac.lha` (both libraries,
the interface, `ambaac.readme`, LICENSE and FAAD2's COPYING); `make test` decodes the fixtures (`tests/fixtures`,
synthetic tones and noise from `tools/mkfixtures.sh`) on the host, libfaad3
within 1 step of the `faad` program's MP4 decode (about 106 dB; the 5.1
file's downmix is libfaad3's own) and FAAD2's fixed point within 2 steps
(about 77-80 dB), and through `ambaac.library` on a
68020 under vamos, which must give the same samples as the host's fixed-
point build (by name, through a hook, mono, after a seek). vamos has no
working FPU, so `ambaacfpu.library` is tested on real hardware or in an
emulator only.

Not tested here: HE-AAC (FFmpeg makes no HE-AAC to test with) and the FPU
build on a 68k.

The library is GPL-3.0-or-later (LICENSE), (c) 2026 Brian King; the
interface (`include/`, `aac_lib.sfd`) is MIT.

## Releasing

1. Set `Version:` in `ambaac.readme`, `LibVersion` in `src/ambaac.c` and
   `LIBDATE` in the `Makefile` to the new version, with a `CHANGES` entry.
2. Actions > **aac.library Draft Release** > Run workflow, with the tag
   (`v` and the version, e.g. `v1.0`). It builds, tests, makes
   `ambaac.lha`, checks Aminet's readme, and makes a draft release.
3. Publish the draft (not as a pre-release). **Publish Aminet release**
   then uploads `ambaac.lha` and its readme to Aminet's `util/libs`. It
   needs the repository secret `AMINET_EMAIL` (the uploader's address; it
   is put in the readme's `Uploader:` line at upload only, never kept
   here). It can also be run by hand with a released tag, to retry.
