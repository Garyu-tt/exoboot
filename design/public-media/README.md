# Presentation media source

`render.py` draws a handheld-device illustration and places attributed content
in its screen. Run `python3 design/public-media/render.py` from the repository
root. Python 3 and Inkscape are required for PNG export. No downloads or
hardware actions occur.

- `upstream/exoboot-home-r02.svg` is the unchanged R02 reference screen from
  Exoboot commit `b0737db613d491d8c71fb6db922cc891b322c5c5`,
  `design/exoboot-ui-r02/screens/exoboot-home.svg`.
- `upstream/LICENSES.md` preserves the full original Lucide/Feather ISC notice
  and the source attribution for the Exoboot two-chevron geometry.
- The S27 composition reads the byte-exact PNG documented in
  [media provenance](../../docs/public/MEDIA_PROVENANCE.md).

The device frame is newly drawn. The reference composition is visibly marked as
synthetic design material. The S27 composition retains the distinction between
real framebuffer contents and an illustrated device; it is not a camera photo.
The original PNG is available separately. No unrelated desktop pixels, identities
or private paths are published.

The SVG reference keeps its original font declarations. The provided PNGs are
fixed exports from the available Inkscape environment. The new banner/diagram
system has separately outlined typography and bundled font inputs in
[public-identity](../public-identity/).
