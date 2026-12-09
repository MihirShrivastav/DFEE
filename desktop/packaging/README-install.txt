Film Lab — installation & Lightroom setup
==========================================

Film Lab works two ways:
  - On its own: open Film Lab and edit RAW files (and TIFFs) directly from its
    library. RAWs are developed to look like Lightroom's default rendering
    before the film treatment is applied.
  - From Lightroom: send a photo with Lightroom's "Edit In" menu and save the
    result back into your catalog.

1. INSTALL
   - Installer: run FilmLab-Setup.exe and follow the prompts, OR
   - Portable:  unzip the "FilmLab" folder anywhere (keep all files together)
                and note the path to FilmLab.exe.

   To update an existing installer-based copy, run the newer FilmLab-Setup.exe.
   It closes Film Lab if needed and replaces the app files in the same location.
   Your settings and logs are kept. To remove it completely, use "Uninstall Film
   Lab" from the Start menu or Windows Settings > Apps.

2. USE IT ON ITS OWN
   - Start Film Lab, add a folder of photos to the library (or use Open), and
     pick a photo. Supported: most camera RAW files (Sony, Nikon, Canon, Fujifilm,
     Panasonic, Olympus/OM, Pentax, Samsung, Hasselblad, DNG) and TIFF.
   - Colour matches Lightroom most closely when Lightroom Classic (or Adobe's
     free DNG Converter) is installed on the same computer: Film Lab then uses
     the camera colour profiles those apps install. Without them it falls back
     to generic camera colour.
   - Export saves next to the original file.
   - Nikon High Efficiency RAW (HE / HE*) is supported for cameras handled by
     the bundled LibRaw snapshot. Large RAW files can require substantial memory;
     close other applications if a full-resolution export exceeds the safe budget.

3. HOOK IT INTO LIGHTROOM CLASSIC (one time)
   Edit > Preferences > External Editing.
   Under "Additional External Editor" set:
       Application : <install folder>\FilmLab.exe
                     (installer default: C:\Program Files\Film Lab\FilmLab.exe)
       File Format : TIFF
       Color Space : sRGB
       Bit Depth   : 16 bits/component
       Compression : None
   (Use sRGB exactly. Film Lab reads the TIFF as sRGB; ProPhoto or Adobe RGB
    would come in with darker shadows and muted colour.)
   Then, from the "Preset" dropdown at the top of that panel, choose
   "Save Current Settings as New Preset..." and name it  Film Lab.
   Click OK.

4. USE IT FROM LIGHTROOM
   - Select a photo in Lightroom.
   - Photo > Edit In > Film Lab.
   - Choose "Edit a Copy with Lightroom Adjustments" and click Edit.
   - Film Lab opens on that image. Pick a film stock, adjust, then click
     "Save & Return to Lightroom".
   - The finished copy appears stacked next to your original in Lightroom.


EXPORTING A PHOTO (standalone mode)
-----------------------------------
File > Export (Ctrl+S) opens the export sheet.

- Preset: Instagram (JPEG, 1080 px wide), Web 2048 (JPEG, 2048 px long
  edge) or Print full size (16-bit TIFF, ZIP compressed, original size).
  Changing any setting marks the preset "(edited)". The + button saves the
  current settings as your own preset; your presets can be renamed or deleted.
- Format: JPEG, PNG or TIFF, 8- or 16-bit. Every file is sRGB with
  an embedded sRGB profile. JPEG can be limited to a file size in KB; the
  quality is lowered until it fits. TIFF can be uncompressed, LZW or ZIP.
- Size: original, width & height, long or short edge, megapixels or
  percentage, in px, in or cm at the chosen ppi. With the chain locked the
  other side follows the photo's ratio; unlocked, the photo fills exactly the
  width and height you set and the edges are cropped (never stretched), e.g.
  1080 x 1350 for a 4:5 post. "Don't enlarge" never makes the photo bigger
  than the original; the sheet then shows the ppi a print really gets.
- Sharpening: off, screen, matte or glossy paper, at low, standard or high.
- Metadata: camera and capture details are copied by default. Location is
  copied only if you turn it on. Artist and Copyright are written when
  filled in. "Strip all" removes everything except the colour profile.

Smaller exports render faster: when the output is well below the original
size, Film Lab renders at a reduced size for most stocks.
"Save & Return to Lightroom" ignores these settings: it always writes the
16-bit uncompressed sRGB TIFF Lightroom expects.
