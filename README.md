# ArcTrek

ArcTrek is a native Archimedes conversion of [ts-trek](https://github.com/JamesRandall/ts-trek). Command a single starship across an eight-by-eight galaxy, with an eight-by-eight short-range scanner in every quadrant. Destroy the invading fleet before it destroys your hull. The time you take counts against your final score.

| A3000 bridge | A5000 VGA bridge |
| --- | --- |
| [![ArcTrek running on an emulated A3000](docs/a3000-bridge.png)](docs/a3000-bridge.png) | [![ArcTrek running on an emulated A5000](docs/a5000-bridge.png)](docs/a5000-bridge.png) |

## Box and flight handbook

[![ArcTrek disc box, front and back](output/artwork/ArcTrek-Box-Preview.png)](output/artwork/ArcTrek-Box-Preview.png)

The [flight handbook](output/pdf/ArcTrek-Flight-Handbook.pdf) is a 12-page A5 booklet covering your first orders, navigation, weapons, repairs and a worked Scout encounter, with a command card on the back. To fold a printed copy, use your PDF viewer’s booklet setting with A4 paper and double-sided printing.

[Front cover](output/artwork/ArcTrek-Box-Front.png) · [Back cover](output/artwork/ArcTrek-Box-Back.png) · [3D box (GLB)](output/artwork/ArcTrek-Box.glb) · [Apple Quick Look (USDZ)](output/artwork/ArcTrek-Box.usdz)

## Machines

| Disc image | Machine | Display |
| --- | --- | --- |
| [ArcTrek-A3000.adf](ArcTrek-A3000.adf) | A3000, ARM2, 1 MiB, standard 15 kHz monitor | Mode 12, 640 × 256, 16 colours |
| [ArcTrek-A5000-VGA.adf](ArcTrek-A5000-VGA.adf) | A5000, ARM3, 2 MiB, VGA monitor | Mode 27, 640 × 480, 16 colours |

Each image is a self-contained 800 KiB ADFS D-format floppy. Mount the appropriate image in an Archimedes emulator, or write it to a double-density floppy with an ADFS-capable image writer. Open the disc in the RISC OS desktop and double-click **!ArcTrek**. The application can also be copied to an ADFS hard disc. Choose **New Game** to start.

The two editions play the same mission. Both carry the original title ship, scanner pieces, warp ship and eight sampled sound effects. Each edition has its own raster artwork and lettering. The VGA edition draws at its full vertical resolution. The A3000 edition compensates for its taller pixels.

## Flying the ship

| Control | Action |
| --- | --- |
| Drag your ship to an empty scanner square | Move on impulse. Movement costs energy and gives local enemies a turn. |
| Select an enemy | Inspect its hull, shields and energy. Add a target or assign two or three shots to it. Click a target slot to remove that shot. |
| Phasers and Torpedoes tabs | Inspect each weapon. The ten segments of the phaser Energy control set the cost and power of each shot. The red buttons fire the selected volley. Phasers strip shields efficiently. Torpedoes do the most damage against an exposed hull. |
| Ship in the shield diagram | Raise or lower shields. Click a quadrant arc or its label to recharge that facing from main energy. Equalize shares shield energy among the four facings. Transfer draws it back into main energy. |
| Long Range | The three counts in each mapped quadrant are enemies, starbases and stars. Select a quadrant and warp speed, then click Engage. Slower warp generates more energy. Higher speeds save stardates. |
| Starbase | Move into an adjacent square, lower shields and select the base to dock. Bases have finite energy and torpedo stocks. |
| Status | Click systems to give them repair priority. Systems repair as time passes. In a clear quadrant you can stand down for repairs. Hull repair requires docking. |
| Logs and menu | Read combat reports or view your score and return to the title screen. The red bomb opens the self-destruct confirmation. |

**Keyboard shortcuts** include Space for shields, L for Long Range, S for Status, G for Logs, P for phasers and T for torpedoes. In Long Range, the arrow keys select a quadrant, plus and minus change speed, and Return engages. Escape closes a panel or opens the mission menu. Choose Quit on the title screen to return to RISC OS.

## Continuing a mission

Leave the disc writable to save automatically after orders. **Continue** restores the mission on the next launch. ArcTrek alternates between two checksummed files inside the application, so an interrupted write leaves the previous save available. A write-protected copy can still play a mission in memory. In MacArch, use **File → Save Disc Changes** to retain the emulator's disc writes between sessions.

## Building

The ready-to-play images above include all runtime assets. To rebuild, use Python 3, Make and the 26-bit GCCSDK compiler, assembler and Drlink. The Makefile looks for the toolchain in the neighbouring `gccsdk-apcs26/install` directory.

```sh
make
make test
```

For another installation use `make SDK=/path/to/gccsdk-apcs26/install`. The default build uses the packed media in `assets/`. To regenerate these files from TS-Trek, install Pillow and FFmpeg, then run the following before building.

```sh
python3 tools/media.py /path/to/ts-trek
```

The gameplay implementation is in `src/game.c`. Energy and health use tenths of a unit, and the ship's clock uses thousandths of a stardate. The population matches the reference implementation's inclusive ranges, including 54 Scouts, 36 Warbirds and 9 Cubus. The reference revision used for the conversion is `092629bc2ab3a3827f85dd9d4b041086518dbd13`.

## Verification

`make test` exercises galaxy generation, movement, targeting, shield transfers, repairs, docking, enemy retaliation, victory and defeat. The integration test uses MacArch and Pillow to check both starfield menus and the visible ship during an enemy volley. It also drives the mouse and keyboard, checks sampled audio, reloads the guest-written mission in a fresh machine, and plays both endings. Supply your own ROMs.

```sh
python3 tests/macarch.py --classic-rom /path/to/riscos2_00 --vga-rom /path/to/riscos3_11
```

## License

ArcTrek is released under the [MIT License](LICENSE).
