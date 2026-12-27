sh logic/pc.sh
cp ~/diablo-logic/link.txt build-logic/link-pc.txt
[ -s ~/diablo-logic/undefined.txt ] && head -5 ~/diablo-logic/undefined.txt
[ -s ~/diablo-logic/undefined.txt ] || timeout 30 ~/diablo-logic/logic_pc data/disc/LOGIC.BIN
echo "code $?"
