# Export Settings: Design

Date: 2026-12-09. Status: implemented (branch film-stage-completion).

## Intent

FilmLab's export dialog should cover the options a photographer expects from a
photo editor, for two uses: **posting online** and **printing**. Today it exports
one photo at full resolution, sRGB, with a format, JPEG quality and DPI. There
is no resizing, no output sharpening, no embedded colour profile and no camera
metadata.

Rendering is already slow, so the work must stay efficient:

- A small web export should be much faster than today, not just as fast.
- Nothing may add a second encode or a second full-resolution render.

## Goals

1. **Resize on export.** Modes:
   - original size (default);
   - long edge;
   - short edge;
   - width;
   - height;
   - fit within width × height;
   - megapixels;
   - percentage;
   - **print size** (width × height in inches or cm at the chosen DPI).

   "Don't enlarge" is on by default. Pixel sizes are integers and keep the aspect
   ratio. The dialog shows the resulting pixel dimensions before exporting.

   **Print size with "don't enlarge" (my call):** if the print size needs more
   pixels than the source has, the pixels stay at the source size and the
   written DPI is lowered so the physical print size stays correct. The dialog
   shows it: "Prints 8 × 10 in at 212 ppi (below 300)". With "don't enlarge" off,
   the image is upscaled to the requested DPI. Print sharpening uses the
   effective PPI.
2. **Fast reduced-size render.** When the output is much smaller than the source,
   the engine renders near the output size instead of rendering full resolution and
   throwing pixels away (see "Reduced-size render").
3. **Output sharpening** after resizing, by medium and amount:
   - **Medium:** None (default), Screen, Matte paper, Glossy paper.
   - **Amount:** Low, Standard, High.
4. **Colour profile always embedded** in JPEG, PNG and TIFF. sRGB is the
   default. Display P3 and Adobe RGB (1998) are offered only if a one-time
   measurement shows the pipeline carries colour outside sRGB (see "Wide
   gamut"). This is a fixed product decision, not a per-photo check.
5. **Metadata:**
   - Copy capture details from the original: make, model, lens, focal length,
     aperture, shutter, ISO and date taken.
   - Write Software = FilmLab, and record the film stock in the image
     description.
   - Optional Artist and Copyright text, remembered between exports.
   - "Include location": off by default; copies GPS when on.
   - Optional "Strip all metadata", for privacy.
6. **JPEG file-size limit:** optional, in KB or MB. Quality is searched
   down until the file fits, with a floor; if the floor still doesn't fit, export
   at the floor and say so.
7. **Formats:**
   - JPEG;
   - PNG, 8- or 16-bit;
   - TIFF, 8- or 16-bit, with compression None, LZW or ZIP.
8. **Presets:**
   - **Built in:** Instagram, Web 2048, Print full size.
   - **User:** save, rename and delete.
   - **What a preset stores:** format, quality, size, sharpening, colour space and
     metadata options. Destination and file naming keep their own memory, as
     today.
   - **Edited preset:** changing any value after picking a preset marks it
     "(edited)".

## Non-goals

- Exporting several photos at once; that is a later project reusing these
  settings and presets.
- Watermarks, cropping to an aspect at export, uploading to services, and
  post-export actions beyond the existing "show last export".
- WebP, AVIF and HEIC.
- The Lightroom round trip: it stays a full-size, unsharpened 16-bit TIFF over
  the working file. It should only gain the embedded profile, if that is safe for
  Lightroom (to verify).

## Anti-goals (failure even if it works)

- **Slower full-size export.** A full-size export with default settings must not
  be measurably slower than today.
- **Changed pixels at defaults.** At default settings (full size, no sharpening,
  sRGB), exported pixels must be identical to today's. Only the embedded profile
  and metadata are added.
- **Fake wide gamut:** labelling sRGB-clipped colour as P3 or Adobe RGB.
- **Encoding twice,** or resizing an already-quantised 8-bit image.
- **Different look at small sizes.** A reduced-size render must not look
  different from a full render that is then downsampled. Grain and halation are
  the risk.
- **A wall of controls.** The dialog stays readable; see Layout.

## Constraints

- **Licensing:** FilmLab ships as a closed-source installer, so dependencies must
  be permissively licensed. Exiv2 (GPL) is out.
  - LittleCMS (MIT) is available through vcpkg.
  - libjpeg-turbo, libpng and libtiff are already dependencies.
- **Memory:** the export memory preflight (`session.cpp`, "memory_preflight") must
  account for the new buffers.
- **Repo rules:** tooltips are short and plain; rebuild Release; engine tests use
  the throwing `check()`, not `assert`.

## Approaches

- **A. In the engine (chosen by the user).**
  - Resize, sharpening, profile embedding, metadata and the size-limit search run in
    the C++ export, on the float render before quantisation.
  - Files are written with libjpeg-turbo, libpng and libtiff directly instead of
    `cv::imwrite`.
  - Presets and the dialog live in the desktop app.
  - **Why:** one encode, full precision, one path for every format, and it enables
    the reduced-size render.
- **B. Post-process in the desktop app with Qt.**
  - Rejected: it double-encodes JPEGs, handles 16-bit weakly, can't write EXIF,
    and is slower on large files.
- **Metadata library:**
  - Exiv2 is rejected for its GPL licence.
  - libexif can't cover PNG or TIFF well.
  - **Chosen:** a small in-house EXIF writer (TIFF-structured IFDs). One blob
    serves JPEG APP1 and PNG `eXIf`; TIFF uses libtiff's EXIF directory.

## Decided How

### Export flow (engine)

1. Resolve the output size from the size settings and the source size (pure
   function, unit-tested).
2. Choose the render scale (see "Reduced-size render").
3. Render (existing film pipeline) at that scale.
4. Resample to the exact output size:
   - downscaling: area-averaging (`cv::INTER_AREA`);
   - upscaling: Lanczos.

   This runs in linear float.
5. Output sharpening, if chosen.
6. Colour space conversion (LittleCMS, float), only for a wide-gamut target.
7. Encode once, with the embedded ICC profile and the EXIF block.
8. For the JPEG size limit, encode to memory and search the quality setting (at
   most about 7 encodes), then write.
9. Write to a temporary sibling, then rename, as today.

### Reduced-size render

- **When it applies:** the output long edge is at most about 70% of the source
  long edge. Otherwise render full size, as today.
- **Render size:** render at output size × an oversample factor, then
  area-downsample to the exact size. The builder sets the factor; start at 1.5.
- **Decode:** when the render size is at most half the source, use the half-size
  decode.
- **Effects:** spatial effects use the existing proxy `pixel_scale` mechanism
  (`session.cpp` near line 3362), as previews do.
- **Parity requirement:** for each of these films, the reduced render must match
  a full render that is then area-downsampled to the same size, within a
  tolerance:
  - Portra 400;
  - CineStill 800T (strong halation);
  - one heavy-grain stock.

  Compare mean ΔE and grain RMS on a crop. The builder sets the tolerance and
  records it. If a stock fails, that stock renders full size until fixed. Parity
  wins over speed.

### Output sharpening

- **Method:** unsharp mask on luminance only, after resizing.
- **Strength:** radius and amount from the medium, the amount setting, and the
  output resolution (pixels for screen, PPI for print). This follows the
  established output-sharpening practice that Lightroom's model derives from.
  The builder researches published parameters before choosing.

### Wide gamut

- **Step one** of the work is to measure whether a typical render holds
  significant colour outside sRGB before the final encode. Test saturated
  flowers, neon, and a saturated stock such as Ektar.
- **Threshold (my call):** "significant" means at least 1% of pixels on the
  saturated test images fall more than ΔE00 2 outside the sRGB gamut, measured
  on the float render before the clamp in `linear_to_srgb_channel`.
- **If not:** the colour-space choice is hidden, sRGB is embedded, and the gap
  is recorded in the export docs. Presets then store sRGB.
- **If so:** offer Display P3 and Adobe RGB (1998), converted with LittleCMS.
  Profiles are generated with LittleCMS from standard primaries and transfer
  curves, so no ICC files are shipped.

### Metadata

- **Source:** extend `NativeRawMetadata` with GPS, which LibRaw already parses.
  Rendered TIFF inputs carry their own EXIF; read it where LibRaw exposes it.
  Fields the source lacks are omitted, not invented.
- **Written fields:**
  - DateTimeOriginal;
  - Make, Model and LensModel;
  - FNumber, ExposureTime, ISOSpeedRatings and FocalLength;
  - Software ("FilmLab <version>");
  - ImageDescription (the film stock name);
  - Artist and Copyright;
  - XResolution and YResolution from DPI;
  - GPS only when "Include location" is on.
- **Strip all metadata:** writes only the colour profile and DPI.

### Desktop

- **`ExportPrefs`:** new persisted fields for the new settings, plus presets
  (stored in the same QSettings group).
- **Built-in presets:**

  | Preset | Format | Size | Sharpening | Colour | Metadata |
  |---|---|---|---|---|---|
  | Instagram | JPEG 90 | width 1080 (portraits taller than 4:5 are cropped by Instagram; users crop first) | Screen, Standard | sRGB | copy, no location |
  | Web 2048 | JPEG 85 | long edge 2048 | Screen, Standard | sRGB | copy, no location |
  | Print full size | 16-bit TIFF, ZIP | original size | none | Adobe RGB if offered, else sRGB | copy, no location |

- **`NativeExportRequest`:** extended with the new fields. The defaults reproduce
  today's behaviour.

### Layout

The export sheet keeps its single column. In order:

1. **Preset** picker at the top, with a save button.
2. **Save to** and **File name**, as today.
3. **Format** (format, quality or bit depth, compression, size limit).
4. **Image size** (mode, values, don't enlarge, resulting "W × H px").
5. **Output sharpening.**
6. **Colour** (only if wide gamut is offered).
7. **Metadata.**

Sections 4–7 are collapsible and show a one-line summary when collapsed, such as
"Long edge 2048 px". The sheet scrolls if needed.

```
 Export
 Preset      [ Web 2048 (edited)   v ] [Save…]
 Save to     [ Exports             v ] [*]
 File name   [ {name}_{film}          ]
 Format      [ JPEG v ]  Quality [====|--] 85   [ ] Limit to [ 2 ] MB
 > Image size        Long edge 2048 px  ->  2048 × 1365 px
 > Sharpening        Screen, Standard
 > Metadata          Copy · no location · © Mihir
                                   [Cancel] [Export]
```

## Testing

- **Engine (`test_core.cpp`, throwing `check`):**
  - size resolution for every mode, including don't enlarge and print size;
  - default-settings pixel identity against today's path;
  - ICC present in JPEG, PNG and TIFF;
  - EXIF round trip: read back with LibRaw or a minimal parser;
  - location excluded by default;
  - strip-all;
  - size-limit convergence and floor;
  - reduced-render parity, per the tolerance above.
- **Timing:** report the time for a ~2048 px export against a full-size export
  on a 24–60 MP RAW. The expectation is several times faster; record the
  measurements.
- **Desktop:** `ExportPrefs` persistence, preset save/rename/delete, the
  "(edited)" state, and the built-in presets' values.

## Left to the Builder

- Whether sizes are measured on the cropped image (they should be: the crop
  defines the photo), and encoder settings that keep default pixels identical.
- Whether DPI is stored in presets, and whether reduced renders go through the
  preview path or the export path (the parity test decides).

- The oversample factor and the parity tolerance.
- Sharpening radii and amounts, after researching published output-sharpening
  practice.
- The size-limit quality floor and search bounds.
- Exact EXIF tag encoding details.
- Whether the Lightroom round-trip TIFF gains an embedded sRGB profile. Verify
  that Lightroom reads it correctly first; otherwise leave it unchanged.
- Control styling, within the existing v2 inspector components.
