# BSPSPLIT host test

Checks `m4/source/jk_bspsplit.cpp` against real map files. For each map it compares every lump's bytes, and checks the checksum against OpenJK's MD4 `Com_BlockChecksum` over the whole file. It also runs synthetic files that exercise the padding edge cases.

```
g++ -O2 -DJK_BSPSPLIT_HOSTTEST -I. -o /tmp/bspsplit_test host_test.cpp ../../m4/source/jk_bspsplit.cpp
/tmp/bspsplit_test path/to/*.bsp
```

Map files come from your own game data. Do not commit them.

Dec 20 result (ctf1, ctf2, ctf4, ctf5 from assets3.pk3, 7.5 to 9.5 MB each): all lumps match, all checksums match, and every allocation is freed. In the 3DS build under Azahar, ctf1 loaded through CM as 18 buffers with checksum 674a675f, the same value as the host test.
