/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 STUDIOMORPHIK */
/* (0.42) The panel's 0.42 code on the FM-1 (app.c's DAB42_CODE, dabke.h), in a unit of its own linked after the engine,
 * so placed after all of 0.41's: app/layout042.py takes it out of the unity build and gives it to the build as this
 * unit's code (fm1.toml o2, ir_pass). This file itself has none: on the host, and in the browser's emulator, that code
 * is the unity build's, as all of app.c */
typedef int dabke_x42_unit;              /* (a unit has something) */
