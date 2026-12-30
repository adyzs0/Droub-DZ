DONE (tested outside Unreal): 01 audit + fresh 0.1.4 save (no import, by request), 09 car data + buying/selling + plates, 11A/11B roads, 09A indicator rules, 02 chapter 01 rules
WRITTEN, never compiled in Unreal: 02A walking/cameras/exit, 02B bakery, 03 menus, 05 FPS counter, 08 store preview, 09A lamps (Source/Droub)
FILES: Source/Core/DroubAlgiers.h, DroubLife.h; Source/Droub/*; Tools/import_osm.py; Data/osm/corrections.json
CHECKS: Tools/run_tests.sh -> 98 + 225 checks pass; GPS route garage-bakery-family-Sablettes-garage driven, 13 km
BLOCKER 1: no reachable Unreal machine (no runner labelled "unreal", GitHub billing stopped, no Epic access). build-exe.yml builds, launches and tests once one exists
BLOCKER 2: no push access to zizouzako62-lab repo; work is on adyzs0/Droub-DZ, branch work/0.1.4-algiers
GAPS: eight legacy events not relocated, Custom graphics preset, Tamazight, voices
NEXT: fix the first Unreal compile, play the first ten minutes, then 07 collisions and 03A/03B people and gaming cafe
