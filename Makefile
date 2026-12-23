# DUTY RANGE for Nintendo DS. Needs BlocksDS (https://blocksds.skylyrac.net).
BLOCKSDS	?= /opt/wonderful/thirdparty/blocksds/core
NAME		:= DutyRange
GAME_TITLE	:= Duty Range
GAME_SUBTITLE	:= Law enforcement range sim
GAME_AUTHOR	:= Dan Schwebel
SOURCEDIRS	:= source gfx
INCLUDEDIRS	:= gfx
LIBS		:= -lnds9 -lm
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile

# Regenerate art and audio from source: needs node + playwright, python3 + numpy + pillow
.PHONY: assets
assets:
	node tools/art/render.js build/raw
	python3 tools/art/build_assets.py build/raw gfx
