# FREEPOET Grid: main PCB

Production files for the FREEPOET Grid main board, revision 2026-11-29.

The board is a 16 x 8 grid of 128 keys, each with an SK6812MINI-B RGB LED, driven by a Raspberry Pi RP2040. It is a 4-layer PCB measuring 248.4 x 120.0 mm and was designed in EasyEDA Pro.

## Contents

| Path | Contents |
| --- | --- |
| [`schematic/Grid_Schematic_2026-11-29.pdf`](schematic/Grid_Schematic_2026-11-29.pdf) | Schematic (2 pages) |
| [`Grid_Gerber_2026-11-29.zip`](Grid_Gerber_2026-11-29.zip) | Gerber and drill files, ready to upload to a PCB manufacturer |
| [`gerber/`](gerber/) | The same Gerber and drill files, unzipped for viewing |
| [`assembly/Grid_BOM_2026-11-29.xlsx`](assembly/Grid_BOM_2026-11-29.xlsx) | Bill of materials, with LCSC part numbers (also as [CSV](assembly/Grid_BOM_2026-11-29.csv)) |
| [`assembly/Grid_PickAndPlace_2026-11-29.xlsx`](assembly/Grid_PickAndPlace_2026-11-29.xlsx) | Component placement for SMT assembly (also as [CSV](assembly/Grid_PickAndPlace_2026-11-29.csv)) |

`gerber/FlyingProbeTesting.json` is the netlist used for flying-probe electrical testing.

## Gerber layers

| File | Layer |
| --- | --- |
| `Gerber_TopLayer.GTL` | Top copper |
| `Gerber_InnerLayer1.G1` | Inner copper 1 |
| `Gerber_InnerLayer2.G2` | Inner copper 2 |
| `Gerber_BottomLayer.GBL` | Bottom copper |
| `Gerber_TopSolderMaskLayer.GTS` / `Gerber_BottomSolderMaskLayer.GBS` | Solder mask |
| `Gerber_TopPasteMaskLayer.GTP` / `Gerber_BottomPasteMaskLayer.GBP` | Solder paste |
| `Gerber_TopSilkscreenLayer.GTO` / `Gerber_BottomSilkscreenLayer.GBO` | Silkscreen |
| `Gerber_BoardOutlineLayer.GKO` | Board outline |
| `Drill_PTH_Through.DRL`, `Drill_PTH_Through_Via.DRL` | Plated holes and vias |
| `Drill_NPTH_Through.DRL` | Non-plated holes |
| `Gerber_DocumentLayer.GDL`, `Gerber_DrillDrawingLayer.GDD`, `Gerber_CustomLayer7.GCL` | Documentation only, not needed for fabrication |

## Key components

| Part | Function |
| --- | --- |
| RP2040 + W25Q128JVSIQ (16 MB flash) | Microcontroller |
| 16 x 74HC165 | Key scanning (shift registers) |
| 128 x SK6812MINI-B-012 | RGB LEDs, one per key |
| SN74AHCT1G125 | 3.3 V to 5 V level shifter for the LED data line |
| TLV1117LV33 | 3.3 V regulator |
| USB-C (KH-TYPE-C-16P) | Power and data |

The key positions use the footprint `grid_key_adafruit`, which has no orderable part: it is the pad pattern for the silicone button pads.

## Ordering

1. Upload `Grid_Gerber_2026-11-29.zip` to your PCB manufacturer. The files were exported from EasyEDA Pro and are set up for JLCPCB, but any manufacturer that accepts RS-274X Gerbers works.
2. For assembled boards, also upload the BOM and pick-and-place files from `assembly/`. The `Supplier Part` column holds LCSC part numbers.
3. Flash the firmware as described in the [main README](../../README.md).

## Revisions

| Date | Files |
| --- | --- |
| 2026-11-29 | This folder |
| 2026-01-13 | [`../SCH_Schematic1_2026-01-13.pdf`](../SCH_Schematic1_2026-01-13.pdf) (earlier schematic, kept for reference) |
