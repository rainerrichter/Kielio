# PlatformIO pre-Script: LVGLs ARM-Helium-Assemblerdatei passt nicht zum ESP32 (Xtensa).
# Waveshare empfiehlt, sie zu deaktivieren. Wir benennen sie vor dem Build um.
Import("env")
import os, glob

libdeps = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"))
for f in glob.glob(os.path.join(libdeps, "lvgl", "**", "lv_blend_helium.S"), recursive=True):
    os.rename(f, f + ".disabled")
    print("lvgl_fix: deaktiviert", f)
