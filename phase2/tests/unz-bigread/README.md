Host test for the M5B50 BIGREAD change in m4/minizip/unzip.c.
Build: gcc -O1 -w -DUSE_FILE32API -I<OpenJK>/lib/minizip/include/minizip -I../../m4/minizip host_test.c ../../m4/minizip/unzip.c ../../m4/minizip/ioapi.c -lz -o host
Run:   ./host <your own pk3> <read size>   (reads every file, checks size + CRC)
Add -DJK_UNZ_BIGBUF=16384 to test the old 16 KB route, -fsanitize=address for memory errors.
Dec 21 run on assets3.pk3: 16/16 files OK at read sizes 1000..10000000, 16 KB route OK, ASan clean.
Bring your own pk3: no game data in this repo.
