# M5B50 (55.0.0) = M5B49 54.0.1 + BIGREAD + UI pool report

- BIGREAD (m4/minizip/unzip.c): a file's compressed data is read in requests
  of up to 128 KB (its whole size when smaller) instead of 16 KB. M5B48 hardware:
  the 11.8 MB humanoid GLA took 11 s, each 1.3 MB player GLM ~6 s, fsread 73 s
  over 3532 files in the yavin1 load; SD requests are the cost, not bytes.
  The big buffer is plain malloc (fails quietly, no zone recovery / sound
  dumps); otherwise the old 16 KB zone buffer is used. Freed by origin.
- UI pools: String_Report after each of the first 8 menu loads, to size the
  4 MB memoryPool / 2 MB strPool before trimming them for main memory.
- Checked: host test (tests/unz-bigread) 16/16 files size+CRC at read sizes
  1000..10 MB, old route, ASan clean; emulator boot + ctf1 split load checksum
  674a675f unchanged.
