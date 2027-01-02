# ambaac.library

AAC (AAC-LC, HE-AAC v1 and v2) in MP4/M4A files or ADTS streams, decoded
by the 680x0 itself to 16-bit PCM, for Ambiance where there is no ZZ9000
to decode it on its ARM. Made for fast 68k systems (an emulator's JIT, a
PiStorm with Emu68, a 68060 at 100 MHz); Ambiance times it at each start
before offering AAC (src/aac68k.c).

| Library | Build | For |
|---|---|---|
| `ambaac.library` | FAAD2's fixed point, `-m68020` | 68020 and up, no FPU |
| `ambaacfpu.library` | libfaad3 (FAAC's decoder, floating point), `-m68040 -mtune=68060 -m68881` | a 68040 or 68060 with its FPU (or an emulator's) |

The interface is `include/libraries/ambaac.h` and `aac_lib.sfd`:
`AacOpen` (a file by name, or the program's hook for its bytes),
`AacRead` (interleaved 16-bit frames, stereo or mono), `AacSeek` (by
milliseconds) and `AacClose`. The decoder runs on each stream's own
48 KB stack.

Both decoders are git submodules, used unchanged: clone with
`--recursive`, or run `git submodule update --init`.

- `third_party/faac`: FAAC (github.com/FreewareAdvancedAudio/faac, d5dba25,
  1 Jan 2027), for its decoder libfaad3, LGPL-2.1-or-later (`COPYING`):
  `ambaacfpu.library`, AAC-LC, HE-AAC v1 and v2 (its USAC and DAB are left
  out; only the decoder's files are built). FAAD2 2.12 is itself now a shim
  over it.

  `src/faad3_neaac.c` gives `aac.c` the part of FAAD2's `NeAACDec*`
  interface it uses, over libfaad3: the first frame gives no samples and
  more than two channels are downmixed, as FAAD2 did, so positions and
  seeks are unchanged. Only the 5.1 downmix's levels differ (libfaad3
  scales it so it cannot clip). `AACF_SBR_CORE` has no effect here:
  libfaad3 has no such switch, and it would save no time (libfaad3 runs
  the whole SBR either way), so HE-AAC comes at its full rate.

  Two small speed-ups for 32-bit CPUs (a 32-bit `bits_skip`, and PNS
  scales from a table instead of `powf`; 1-2% on a 68060) are offered to
  FAAC; the submodule moves on when FAAC has them.

  The FPU library is built `-mtune=68060`: GCC's `-m68040` clips samples
  with FScc, which the 68060 does not have and emulates in 68060.library
  (45% of FAAD2's decode, and libfaad3 had it too). `-mtune=68060` is still
  68040 code.

  On Brian's A3000 (68060 at 100 MHz, 1 Jan 2027) the library decodes 30 s
  of 44.1 kHz stereo at 128 kbit/s in 9.2 s, 3.3 times real time (21.9 s
  with 1.0's FAAD2), and HE-AAC v1 at 1.2 times (0.77). 240 damaged files
  (cut, hit, overwritten) decoded under AddressSanitizer and UBSan without
  a fault.
- `third_party/faad2`: FAAD2 2.11.2 (tag 2.11.2, 673a22a, from
  github.com/FreewareAdvancedAudio/faad2, formerly knik0/faad2),
  GPL-2.0-or-later, for `ambaac.library` (its fixed point). Its asserts
  are left out (`NDEBUG`) and `ps_dec.c`'s one `fprintf` is a stub: the
  library has no stdio.
- `src/aac.c`, `mp4.c`, `io.c`, `io.h`, `mp4.h`, `track.h`: ambaudio's track
  reader (github.com/luvwagn/aarambaudio, 7bc24c5), MIT. Its AAR file calls
  are answered by `src/ambaac.c` (`src/port/aar/app.h`); `aac.c`'s
  changes: the switch for HE-AAC at its core rate (`AACF_SBR_CORE`), and
  `track_decode` hands back the PCM buffer after `decode_frame`, which may
  grow it (also aarambaudio#8).
- `src/libinit.c`, `libinit.h`, `stack.s`: as ambmpega.library's.

Its home is github.com/luvwagn/aac.library; Ambiance has it as a
submodule in `extras/aac68k`.

`make` builds both; `make lha` makes `build/ambaac.lha` (both libraries,
the interface, `ambaac.readme`, LICENSE, FAAD2's and libfaad3's COPYING); `make test` decodes the fixtures (`tests/fixtures`,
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
