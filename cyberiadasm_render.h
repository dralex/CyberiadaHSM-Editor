/* -----------------------------------------------------------------------------
 * CyberiadaPro, the Cyberiada State Machine Editor
 * -----------------------------------------------------------------------------
 *
 * The scene rendering and image comparison for exports and the batch mode
 *
 * Copyright (C) 2026 Alexey Fedoseev <aleksey@fedoseev.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see https://www.gnu.org/licenses/
 *
 * ----------------------------------------------------------------------------- */

#ifndef CYBERIADA_SM_RENDER
#define CYBERIADA_SM_RENDER

#include <QString>

class CyberiadaSMEditorScene;

// one scene unit per pixel
const int RENDER_DEFAULT_DPI = 96;

// a raster export of a very large diagram is scaled down to fit these bounds, so it
// never asks for an image too big to allocate; the side cap is Qt's raster paint-engine
// coordinate limit, beyond which the drawing would be clipped. the vector formats are
// exact and ignore both.
const int RENDER_MAX_RASTER_SIDE = 32767;
const double RENDER_MAX_RASTER_PIXELS = 64.0 * 1024 * 1024;

// render the scene into an image file (the selection is cleared first); the
// raster formats are chosen by the file suffix, svg and pdf are vector. dpi
// scales the raster output (96 = one scene unit per pixel, today's 1:1) and is
// stamped into the image; it does not affect the vector formats. fontFamily, when
// not empty, is the font the text is drawn with for this export (the on-screen
// setting is untouched); empty keeps the editor's current font.
// sourceFile, when not empty, is the diagram an SVG records in its metadata with the
// title (EDIT-IO-8); the other formats ignore it.
bool renderScene(CyberiadaSMEditorScene* scene, const QString& path, QString* error,
                 int dpi = RENDER_DEFAULT_DPI, const QString& fontFamily = QString(),
                 const QString& sourceFile = QString(), const QString& title = QString());

// compare two images: a pixel differs when any channel delta exceeds epsilon,
// the images match when the differing fraction is not above max_diff_fraction;
// returns 0 on match, 1 on mismatch, -1 when an image cannot be read
int compareImages(const QString& a, const QString& b, int epsilon,
				  double max_diff_fraction, QString* report);

#endif
