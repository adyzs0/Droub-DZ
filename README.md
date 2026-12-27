# Droub DZ | دروب DZ

*من الحومة للقمّة — from the neighbourhood to the top.*

An open-world racing game for Windows set in Algeria, starting in Bouira. Built with Unreal Engine 5 and C++. This version contains the source for the first drive: leave the garage, follow the GPS to the workshops, race three rivals on the expressway, earn credits and save.

> **Status 0.1.0** — the driving, race, GPS, weather, ownership and save rules are tested outside Unreal. The Unreal project has **not been compiled or played yet**. See [Docs/PROGRESS.md](Docs/PROGRESS.md).

## ✨ Features

- **First Bouira route** — garage, underpass, workshop courtyard, three-lane expressway with concrete barriers and a flyover
- **Vehicle simulation** — suspension, weight transfer, tyre slip, turbo, automatic and manual gears, ignition that really cuts power
- **Three rivals** — Samir, Lina and Moh use the same physics as the player
- **Drive-in races** — stop in the marked zone and press E; the map only sets the GPS
- **Day, night and weather** — 72-minute day, rain that builds up, roads that dry slowly
- **Three graphics buttons** — «بيسي خرا», «بيسي متوسط», «بيسي تع ناسا», with a 15-second rollback
- **50-car catalogue** — driving data for 10 free cars and 40 pack cars, each with its own numbers
- **Safe saves** — a damaged or interrupted save falls back to the previous one

## ⌨️ Controls

| Key | Action |
|---|---|
| W / S | Accelerate / brake, then reverse |
| A / D | Steer |
| Space | Handbrake |
| I | Ignition |
| L / B | Cycle lights / hold or flash high beams |
| Shift | Arcade boost (off in stock races) |
| T, then Q / F | Manual gears, shift down / up |
| C / M | Camera / map |
| E / X | Enter race / cancel race |
| R | Recover to the road or last checkpoint |
| Esc or P | Pause and settings |

A gamepad also works: triggers, left stick, B handbrake, A boost, X enter.

## 🛠️ Setup

1. Install Unreal Engine 5.8 from the Epic Games Launcher, and Visual Studio with the *Game development with C++* workload.
2. Clone this repository with Git LFS installed.
3. Run `Tools\build_windows.bat "C:\Program Files\Epic Games\UE_5.8"`.
4. Play `Build\Windows\Droub.exe`.

To work in the editor instead, open `Droub.uproject`, accept the rebuild, run `Content/Python/droub_setup.py` once from *Tools > Execute Python Script*, then press Play. The level builds itself from code. Another 5.x version may work: right-click `Droub.uproject` and choose *Switch Unreal Engine version*.

Tests without Unreal (Linux or WSL, needs g++ and Python 3): `Tools/run_tests.sh`

## 🗂️ Project layout

- **Source/Core** — driving and race rules in portable C++17
- **Source/Droub** — the Unreal layer: cars, world, HUD, sound, graphics
- **Data** — cars, wilayas and events in CSV; run `python3 Tools/gen_data.py` after a change
- **Tests** — rule tests, full simulated races and a syntax check for the Unreal layer

## ⚠️ Limitations

- Car bodies, buildings and signs are temporary shapes generated in code, not final art
- One race is wired into the world; the other 35 events are catalogue entries
- Only the first district of Bouira exists; no other wilaya has been built
- No traffic, wipers, horn, photo mode, tuning or real store yet
- The road layout is original and is not surveyed geography

## 📋 Requirements

- Windows 10 or 11, 64-bit
- Unreal Engine 5.8 and Visual Studio to build
- Performance has not been measured on any machine

<p align="center"><b>Droub DZ — من البويرة، لكامل الجزائر</b></p>
