# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
# PlatformIO pre-Script: LVGLs ARM-Helium-Assemblerdatei passt nicht zum ESP32 (Xtensa).
# Waveshare empfiehlt, sie zu deaktivieren. Wir benennen sie vor dem Build um.
Import("env")
import os, glob

# WebSockets NETWORK_CUSTOM includes a declaration-only example with the same
# name. CCFLAGS precedes library CPPPATH so our concrete adapter is selected in
# every translation unit, without modifying dependencies. main.cpp asserts it.
env.Prepend(CCFLAGS=["-I" + os.path.join(env.subst("$PROJECT_DIR"), "include")])

libdeps = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"))
for f in glob.glob(os.path.join(libdeps, "lvgl", "**", "lv_blend_helium.S"), recursive=True):
    os.rename(f, f + ".disabled")
    print("lvgl_fix: deaktiviert", f)
