cd /d/vs-cheviman/diablo-saturn
(cat logic/some.txt; for f in main assets language stubs; do echo @logic/$f.cpp; done) | sed 's|[/@\\]|_|g; s|^|build-logic/all/|; s|$|.o|' > build-logic/objs.txt
/d/vs-cheviman/s3k-decomp/janus/bin/sh2eb-elf-g++.exe -m2 -mb -nostartfiles -Wl,--gc-sections -Wl,-e,_logic_run -Wl,-Map,build-logic/logic.map $(ls $(cat build-logic/objs.txt) 2>/dev/null) $* -o build-logic/logic.elf 2> build-logic/link.txt
grep -v "undefined reference\|in function" build-logic/link.txt | head -8
