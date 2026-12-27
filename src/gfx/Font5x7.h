// 5x7 pixel font (hand-made, public domain style glyphs).
// Each glyph is 7 rows; bit 4 of a row is the left-most pixel.
#pragma once

// Returns 7 row bit-masks for character c (unknown characters -> '?').
const unsigned char* fontGlyph(char c);
