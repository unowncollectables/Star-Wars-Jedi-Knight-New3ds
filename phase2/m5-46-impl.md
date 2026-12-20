# M5B46 implementation record (51.0.0)

Base: M5B45 (cb021ad). Build script: phase2/build-m5-46.sh.

## M5B45 on hardware (Nathan, Dec 20; m5b45.log)
- The cutscene crash is gone. yavin1 played after the intro at 15-19 fps.
- SDPROBE: 128 KB written at 1438 KB/s and read at 7529 KB/s. The card is fine; M5B44's ~55 KB/s cache saves were not the card.
- yavin1 led into yavin1b. The load died with a fatal Z_Malloc of 5,314,600 B TAG_HUNKALLOC, right after the yavin1b lightmaps. Nathan: "It quit to the menu again like it does everytime".
- Chain:
  1. yavin1b's map image is 10,959,860 B. The BSP slot held yavin1's 8 MiB backing, and growth mallocs the new take before freeing the old, so it failed (main heap fragmented: 16.9 MB free in 8,860 pieces).
  2. The map went through SPILL into the 20 MiB hunk region.
  3. With the hunk crowded, the world load's 5.3 MB hunk request fell to libc and failed.
- The final dump shows a 6.77 MB hole in the hunk after the cache dumps, but the failure loop never retried the hunk region. Linear had 38 MB free at the map claim and 16.6 MB at death.

## Changes (z_memman_pc.cpp)
- BSPGROW: when growth fails, release the old backing and retry the main heap. If that fails, take the backing from the linear heap, keeping 20 MiB of linear free for textures. Otherwise restore the old backing. The backing remembers which heap it came from.
- HUNKRETRY: after any cache dump in the failure loop, a TAG_HUNKALLOC request retries the hunk region.
- LINSPILL: a last resort before the fatal error. Any request of 256 KB or more can come from the linear heap, keeping 3 MiB free. Zone_FreeBlock returns these blocks with linearFree by address.
- No Sys_Sleep(1000) per retry on 3DS. The Windows comment's reason doesn't apply, and each retry cost a second of load.
- Keeps all M5B45 changes (signed char, FX guards, no 10 s cfg writes, texture cache off).

## Checked
- Builds clean; boots in Azahar with no data (clean exit on missing default.cfg).
- Untested past yavin1 on hardware.
