# PC simulator for TURBO RUSH (needs g++ and python3 + Pillow)
#   make preview   -> builds, runs 40 s of scripted gameplay, writes preview.gif
SIM := ./turbo_sim

$(SIM): sim.cpp ../../game.h ../../gfx.h ../../sprites.h ../../font.h
	g++ -O2 -std=c++17 -Wall -o $(SIM) sim.cpp

preview: $(SIM)
	$(SIM) frames.bin 40
	python3 frames2png.py frames.bin png --gif preview.gif --from 40 --to 1000 --step 2 --scale 3

clean:
	rm -rf $(SIM) frames.bin png preview.gif
.PHONY: preview clean
