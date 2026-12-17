# Licensing

This repo mixes code under two licences. Which one applies depends on the
folder.

| Folder | Licence | Notes |
|---|---|---|
| `hal/`, `lib/ui/`, `lib/midi/`, `lib/sd/`, `lib/SdFat/`, `cmake/`, `examples/`, `templates/` | BSD-3-Clause ([LICENSE.upstream](LICENSE.upstream)) | From or built on the official picoTracker firmware (xiphonics). SdFat keeps its own MIT licence. |
| `lib/seqtrak/` | not chosen yet | Our own SEQTRAK SysEx code. It holds no GPL code, so it can stay permissive and be reused anywhere. |
| `lib/midifx/` | GPL-3.0-or-later ([lib/midifx/COPYING](lib/midifx/COPYING)) | MIDI effects ported from [midipal](https://github.com/pichenettes/midipal) by Emilie Gillet, and the router built around them. |
| `apps/seqtrak/` | GPL-3.0-or-later | It links `lib/midifx`. |

## What GPL-3 means for the SEQTRAK firmware

- Anyone who gets the `seqtrak.uf2` firmware must also be able to get its
  full source code under the GPL. This repo is public, so linking to it is
  enough.
- Code copied from `lib/midifx` into another project makes that project
  GPL-3 too. `lib/seqtrak` and the platform libraries have no such
  condition.
- The hardware test example (`examples/hwtest`) does not link `lib/midifx`
  and stays BSD-3-Clause.
