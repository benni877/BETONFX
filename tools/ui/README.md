# Console graphics

The plugin's look is rendered offline by these scripts (Python 3, Pillow, NumPy, SciPy, fontTools)
and baked into `Resources/UI`. The plugin then composites the layers live (see `Source/gui/Console.*`).

1. `export_ui.sh` renders the panel four times (static / lit / glass black / glass white)
   with the final design settings (surface S4g, wall B8, paper P1, light, vignette C, saturation S1,
   realism level 2 with wear and dust at level 4).
2. `knobs_export.py`, `reels_export.py`, `rail_export.py` render the knob filmstrips, tape reels and step keys.
3. `assemble_ui.py` writes `Resources/UI/*` and the generated `Source/gui/ConsoleLayout.h`.

The scripts expect the fonts Oswald and VT323 (both SIL OFL) next to them in `fonts/`, as in the design workspace.
