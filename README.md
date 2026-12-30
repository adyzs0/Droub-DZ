# Droub DZ | دروب DZ

*من الحومة للقمّة — from the neighbourhood to the top.*

An open-world game about driving and daily life in Algiers, built with Unreal Engine 5 and C++. Leave the family garage in Hussein Dey, pick up bread, drop it at the family's door and drive on to Les Sablettes over real streets.

> **Status 0.1.4, in development** — the driving, map, GPS, money, shop, job and save rules are tested outside Unreal. The Unreal project has **not been compiled or played yet**. See [CHANGELOG-0.1.4.md](CHANGELOG-0.1.4.md).

## ✨ Features

- **Real streets** — Hussein Dey to Les Sablettes at 1:1 scale, with one-ways, banned turns, bridges and the promenade
- **On foot or driving** — get out, walk into the bakery, carry the bread and load the boot, in first or third person
- **Twenty cars** — start with the Homa 2 and earn the other nineteen in dinars
- **Two modes** — Missions, or Free exploration with nothing on your back
- **Free driving** — the GPS only guides; it never slows, steers or moves the car
- **Darja first** — menus and dialogue in Algerian Darja, with English available
- **Offline** — no account, no connection, no real payments

## ⌨️ Controls

| Key | Driving | On foot |
|---|---|---|
| W S A D | Accelerate, brake and reverse, steer | Walk |
| Mouse | Look around | Look around |
| G | Get out | Get in |
| E | | Talk, load, knock |
| C / V | Change view / driver's seat | Change view / first person |
| Space | Handbrake | Jump |
| Shift / Ctrl | Boost | Sprint / crouch |
| Z / X / H | Left, right, hazards | H for hazards |
| I / L / B | Ignition, lights, high beam | |
| T, then Q / F | Manual gears, down / up | |
| End / Home | Look back / recentre | |
| M / R / Esc | Map, back to the road, menu | Same |

A ZQSD layout is in the settings: Z and Q drive, W signals left, A shifts down. A gamepad also works.

## 🛠️ Setup

1. Install Unreal Engine 5.8 and Visual Studio with the *Game development with C++* workload.
2. Clone this repository with Git LFS installed.
3. Run `Tools\build_windows.bat "C:\Program Files\Epic Games\UE_5.8"`.
4. Play `Build\Windows\Droub-DZ-0.1.4.exe`.

Tests without Unreal (Linux or WSL, needs g++ and Python 3): `Tools/run_tests.sh`

To refresh the map, save OpenStreetMap API extracts as `.osm` files in one folder and run `python3 Tools/import_osm.py FOLDER`. Hand corrections live in `Data/osm/corrections.json`.

## 🗂️ Project layout

- **Source/Core** — driving, city, money, shop, job and save rules in portable C++17
- **Source/Droub** — the Unreal layer: cars, character, city, menus, sound, graphics
- **Data** — cars, wilayas, communes and the imported map
- **Tests** — rule tests, simulated drives and a syntax check for the Unreal layer

## ⚠️ Limitations

- Cars, people, buildings and trees are temporary shapes generated in code
- One shop can be entered and one mission can be played
- No traffic, pedestrians with routines, voices, football game, phone or police yet
- Terrain is flat, and bridge heights are estimates
- 5 of the 57 communes have roads, and none has been checked on site

## 📋 Requirements

- Windows 10 or 11, 64-bit
- Unreal Engine 5.8 and Visual Studio to build
- Performance has not been measured on any machine

Map data © OpenStreetMap contributors, [ODbL](https://www.openstreetmap.org/copyright).

<p align="center"><b>Droub DZ — من حسين داي للصابلات</b></p>
