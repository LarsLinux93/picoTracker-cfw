# Licensing

This repo mixes code under two licences. Our own work is GPL-3.0-or-later
(Chris, 2026-12-17); the platform we build on stays BSD-3-Clause, because
that code belongs to its authors. Which one applies depends on the
folder.

| Folder | Licence | Notes |
|---|---|---|
| `hal/`, `lib/ui/`, `lib/midi/`, `lib/sd/`, `lib/SdFat/`, `cmake/`, `examples/`, `templates/` | BSD-3-Clause ([LICENSE.upstream](LICENSE.upstream)) | From or built on the official picoTracker firmware (xiphonics). SdFat keeps its own MIT licence. |
| `lib/seqtrak/` | GPL-3.0-or-later ([COPYING](COPYING)) | Our own SEQTRAK SysEx code. `params_gen.cpp` and `tables_gen.cpp` are generated from the seqtrak-editor spec and hold parameter names, value labels, init values, wave names, effect types and effect parameter tables from the Yamaha SEQTRAK Data List. |
| `lib/midifx/` | GPL-3.0-or-later ([lib/midifx/COPYING](lib/midifx/COPYING)) | MIDI effects ported from [midipal](https://github.com/pichenettes/midipal) by Emilie Gillet, the router built around them, and the CC modulators. |
| `lib/modgen/` | GPL-3.0-or-later, with MIT files inside | Modulation sources and note generator cores ported from [Ornament & Crime](https://github.com/mxmxmx/O_C) (Mutable Instruments code by Olivier/Emilie Gillet, O_C code by Patrick Dowling, Tim Churches, Max Stadler and others). The ported files are MIT and keep their MIT notice, as that licence requires; MIT code may be used in a GPL project. Our own files in the folder are GPL-3.0-or-later. |
| `lib/song/` | GPL-3.0-or-later | Song mode engine and file format. |
| `apps/seqtrak/` | GPL-3.0-or-later | It links `lib/midifx`. |

## What GPL-3 means for the SEQTRAK firmware

- Anyone who gets the `seqtrak.uf2` firmware must also be able to get its
  full source code under the GPL. This repo is public, so linking to it is
  enough.
- Code copied from `lib/seqtrak`, `lib/midifx` or our own `lib/modgen`
  files into another project makes that project GPL-3 too. The MIT files
  in `lib/modgen` and the platform libraries have no such condition.
- The hardware test example (`examples/hwtest`) does not link `lib/midifx`
  and stays BSD-3-Clause.
