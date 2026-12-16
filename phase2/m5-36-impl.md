# M5B36 implementation record

Base: M5B35 (fc1b565, merged to main as c5d3422). VER 41984 = 41.0.0. Title ID 0004000004A4C200. SD layout unchanged.

## What M5B35 showed on hardware (Nathan, Dec 14)
- M5B34's death is fixed: the world parse completed (BSPSLOT served 8,153,500 B; hunk peak 11,300,276 B of 20 MiB).
- Load ran 11:30:34 -> 11:34:54 and died in sound registration:
  `Z_Malloc(): Failed to alloc 54144 bytes (TAG_SND_RAWDATA)`, then the music claim
  (1,973,547 B TAG_SND_DYNAMICMUSIC) failed the same way; the error path re-entered and the
  client exited via Sys_Error (recursive error). That exit is the "went back to the menu".
- Pool at the death: arena 100,610,048, uordblks 98,565,928, fordblks 2,044,120 over 8,089 blocks.
- SNDSLOT never carved (39 attempts; linear free 6,030,976 < 24 MiB), so all 10.36 MB of
  SND_RAWDATA rode libc.
- Idle at the same moment: hunk arena 9,651,960 free (largest 9,647,544), png arena 5,242,880,
  workspace arena 5,132,248.
- Bottom screen: panelDrops=11, panelFullUps=11 during the load. A dropped panel TexSub was only
  re-uploaded on the NEXT transfer, so the frame with the drop drew a stale/blank texture: the
  likely source of the white flashes.

## Changes
1. SPILL (m4/code/qcommon/z_memman_pc.cpp, JKSpill_Alloc): when libc malloc fails, before the
   freeup ladder, the claim may borrow an already-carved arena's free space: hunk (keeps 2 MiB),
   png (keeps 2.5 MiB), workspace (keeps 1 MiB). Served only if the arena's largest free block
   >= claim + reserve. Never carves an arena. Z_Free already routes by pointer, so spilled
   blocks return to the arena that served them. Logged "M5B36 SPILL serve/miss/totals".
   Room: about 7.6 + 2.7 + 4.1 = 14.4 MB against the M5B35 numbers.
2. BTMNOW (m4/platform3ds/jk_btm.cpp): on a dropped panel TexSub, do the full re-upload in the
   same transfer.

## Next device run should show
- "M5B36 SPILL serve ..." lines during sound registration, no TAG_SND_RAWDATA failure.
- MAP REACHED / in-game frames.
- No white flashes on the bottom screen during the load (panelDrops may still count; each is
  now repaired in-frame).
- If it still dies: the SPILL totals line in the failure dump gives how much it took.
