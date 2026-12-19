# Research log

- [Krita styles](https://docs.krita.org/en/reference_manual/layers_and_masks/layer_styles.html),
  [selection tools](https://docs.krita.org/en/user_manual/selections.html) and
  [shadow implementation](https://github.com/KDE/krita/blob/master/libs/image/layerstyles/kis_ls_drop_shadow_filter.cpp).
- [GIMP shrink](https://docs.gimp.org/3.0/en/gimp-selection-shrink.html) and
  [GEGL dropshadow](https://gegl.org/operations/gegl-dropshadow.html).
- [libvips](https://www.libvips.org/API/current/), [Qt image buffers](https://doc.qt.io/qt-6/qimage.html),
  [OpenCV morphology](https://docs.opencv.org/4.x/d9/d61/tutorial_py_morphological_ops.html),
  [OpenCV dispatch](https://github.com/opencv/opencv/blob/4.x/modules/imgproc/src/morph.dispatch.cpp)
  and [Pillow filters](https://github.com/python-pillow/Pillow/blob/main/src/PIL/ImageFilter.py).

One cold 1280×720 uint8 contraction with an 11×11 square kernel on a rectangle
with a hole produced mask sum 4590000 in both implementations. Pillow MinFilter
took 196.2 ms, OpenCV erode 9.7 ms including kernel setup. This is a single
local sample. Qt RGBA8888 reported alpha. No builds of Krita, GIMP, GEGL or
libvips were attempted. No third-party editor code was copied.
