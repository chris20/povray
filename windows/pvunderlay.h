//******************************************************************************
///
/// @file windows/pvunderlay.h
///
/// The render shown under the text of a pane: the parts that need no window.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2017 Persistence of Vision Raytracer Pty. Ltd.
///
/// POV-Ray is free software: you can redistribute it and/or modify
/// it under the terms of the GNU Affero General Public License as
/// published by the Free Software Foundation, either version 3 of the
/// License, or (at your option) any later version.
///
/// POV-Ray is distributed in the hope that it will be useful,
/// but WITHOUT ANY WARRANTY; without even the implied warranty of
/// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
/// GNU Affero General Public License for more details.
///
/// You should have received a copy of the GNU Affero General Public License
/// along with this program.  If not, see <http://www.gnu.org/licenses/>.
///
/// ----------------------------------------------------------------------------
///
/// POV-Ray is based on the popular DKB raytracer version 2.12.
/// DKBTrace was originally written by David K. Buck.
/// DKBTrace Ver 2.0-2.12 were written by David K. Buck & Aaron A. Collins.
///
/// @endparblock
///
//******************************************************************************

#ifndef POVRAY_WINDOWS_PVUNDERLAY_H
#define POVRAY_WINDOWS_PVUNDERLAY_H

#include <windows.h>
#include <stddef.h>

#include <map>
#include <set>
#include <string>
#include <vector>

// The picture of the last render can be shown under the text of the editor and the message pane: Scintilla asks a
// function for an image of each line's rectangle while it paints (SCI_SETBACKDROPFUNCTION) and draws it over the
// line's background colors and under its text. The picture is placed and scaled for the pane outside the paint (the
// prepared image below); the function only copies rows from it. This file holds the arithmetic of that: where the
// picture goes, how it is scaled, the rows copied, and how strong it may be shown. The windows, the settings and the
// timer are in pvunderlaygui.cpp.
//
// Rounding: "n / d rounded" below means the nearest whole number, halves up, for n >= 0 and d > 0: (2n + d) / (2d)
// in whole numbers.

namespace povwin
{

// A rectangle of whole pixels: Left and Top are inside it, Right and Bottom just outside, so that its width is
// Right - Left. It is empty when Right <= Left or Bottom <= Top; the empty rectangles made here are 0, 0, 0, 0.
struct UnderlayRect
{
  int         Left ;
  int         Top ;
  int         Right ;
  int         Bottom ;
} ;

inline bool UnderlayEmpty (const UnderlayRect &r)
{
  return (r.Right <= r.Left || r.Bottom <= r.Top) ;
}

inline bool UnderlaySameRect (const UnderlayRect &a, const UnderlayRect &b)
{
  return (a.Left == b.Left && a.Top == b.Top && a.Right == b.Right && a.Bottom == b.Bottom) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Placement: a picture PictureWidth x PictureHeight in an area AreaWidth x AreaHeight. Destination is where the picture
// goes, in the area's pixels (0, 0 its top left); Source the part of the picture that is shown there, in the picture's
// pixels (0, 0 its top left).
//
// The size says how large the two are:
//
// Fit     all of the picture, as large as the area allows: scaled by the smaller of the two ratios AreaWidth /
//         PictureWidth and AreaHeight / PictureHeight (larger or smaller than the picture). When the height's ratio is
//         the smaller or both are equal (AreaHeight * PictureWidth <= AreaWidth * PictureHeight) the destination is
//         AreaHeight high and PictureWidth * AreaHeight / PictureHeight wide, rounded; else it is AreaWidth wide and
//         PictureHeight * AreaWidth / PictureWidth high, rounded. A side that rounds to 0 is 1. The source is the whole
//         picture.
// Fill    the area covered: scaled by the larger ratio, the destination the whole area, and the source a part of the
//         picture with the area's proportions. When the height's ratio is the larger or both are equal (AreaHeight *
//         PictureWidth >= AreaWidth * PictureHeight) the source is PictureHeight high and AreaWidth * PictureHeight /
//         AreaHeight wide, rounded; else it is PictureWidth wide and AreaHeight * PictureWidth / AreaWidth high,
//         rounded. A side that rounds to 0 is 1.
// Actual  1:1: the destination and the source are the smaller of the two widths wide and of the two heights high.
//
// The position says where the two are, each direction on its own. Where the picture (as large as it is shown) is smaller
// than the area, it says where in the area the picture stands; where it is larger, which part of it is seen. The offset
// from the left (the top) is 0 at the left (at the top), (larger - smaller) / 2 rounded down in the center (in the
// middle), so that an odd pixel left over is on the right or at the bottom, and larger - smaller at the right (at the
// bottom). The nine positions are counted row by row from the top left; any other number counts as the middle.
//
// A picture or an area with a side of 0 or less gives two empty rectangles.

enum class UnderlaySize
{
  Fit = 0,
  Fill = 1,
  Actual = 2
} ;

enum UnderlayPosition
{
  upoTopLeft = 0,
  upoTop = 1,
  upoTopRight = 2,
  upoLeft = 3,
  upoMiddle = 4,
  upoRight = 5,
  upoBottomLeft = 6,
  upoBottom = 7,
  upoBottomRight = 8
} ;

const int UnderlayPositionCount = 9 ;

void UnderlayPlace (UnderlaySize Size, int Position, int PictureWidth, int PictureHeight, int AreaWidth, int AreaHeight,
                    UnderlayRect *Destination, UnderlayRect *Source) ;

// Whether a picture of this size at this position stands beside the text: at the right, with a size that can leave room
// for the text at its left (Fit and Actual; Fill is behind all of the text). Such a picture is shown with the strength
// across it of UnderlayColumnAlphas below: stronger where there is no text.
bool UnderlayBesideText (UnderlaySize Size, int Position) ;

//------------------------------------------------------------------------------------------------------------------------
// The scaler. Its source is the render window's 24-bit bitmap (WinLegacyDisplay in pvdisplay.cpp): three bytes a
// pixel in the order blue, green, red; the rows from the bottom of the picture up (the first row in memory is the
// picture's last); each row padded to a multiple of four bytes (UnderlayRowBytes). Its output is red, green, blue,
// alpha, four bytes a pixel, the rows from the top, Stride bytes apart; every pixel's alpha is Alpha.
//
// UnderlayScale scales the part Source of a picture (inside it, not empty) to Width x Height pixels. The two
// directions are treated alike and each on its own; in one direction, with S source pixels and N output pixels:
//
//   N = S   output pixel k is source pixel k (1:1 copies exactly).
//   N < S   reducing: output pixel k covers the span from k * S / N to (k + 1) * S / N of source pixels (source pixel
//           i covering i to i + 1); it is the average of the source pixels in that span, each weighed by the length of
//           its part of the span.
//   N > S   enlarging: bilinear between the source pixels' centers. The center of output pixel k falls at
//           t = (k + 0.5) * S / N - 0.5 in source pixels (source pixel i's center at i). t <= 0 is source pixel 0;
//           t >= S - 1 is source pixel S - 1 (the edges clamped); between, with i = t rounded down and f = t - i, it is
//           (1 - f) times source pixel i plus f times source pixel i + 1.
//
// The value of an output pixel is the sum over the source pixels of the product of the two directions' weights times
// the pixel, worked out exactly, then rounded once (to the nearest, halves up) per channel. Nothing depends on the
// machine: the arithmetic is in whole numbers.

inline size_t UnderlayRowBytes (int Width)
{
  return (((size_t) Width * 3 + 3) & ~(size_t) 3) ;
}

// The bytes of an output of this size (neither side negative). It throws std::bad_alloc, as asking for the memory does, for
// more than a program can have: in a 32-bit program the product would wrap round to a number that it can.
size_t UnderlayImageBytes (int Width, int Height) ;

void UnderlayScale (const unsigned char *Bits, int PictureWidth, int PictureHeight, const UnderlayRect &Source,
                    unsigned char *Out, int Width, int Height, size_t Stride, unsigned char Alpha) ;

// UnderlayScalePart works out a part of that output only: of Source scaled to Width x Height, the pixels inside Window
// (in the output's pixels, 0, 0 its top left; inside the output and not empty, else nothing is written), which are
// Window.Right - Window.Left a row and Window.Bottom - Window.Top rows, to Out. Each pixel has exactly the value it has
// in the whole output, whatever the window: two windows onto one scaled picture join without a seam.
void UnderlayScalePart (const unsigned char *Bits, int PictureWidth, int PictureHeight, const UnderlayRect &Source,
                        int Width, int Height, const UnderlayRect &Window, unsigned char *Out, size_t Stride,
                        unsigned char Alpha) ;

//------------------------------------------------------------------------------------------------------------------------
// The prepared image: the picture placed and scaled, as Scintilla's function draws it in one window.
//
// The picture is placed once, in its place (Place): the room it has as a whole. That is the window's text area when
// the window shows all of the picture, and a larger rectangle when it shows only a part of it: for a file's window
// with the message pane under it, the room the text would have without the pane; for the message pane under a file's
// window, that same room, seen from the pane. A window that comes, goes or changes its size in front of the place
// leaves the picture where it is and as large as it is; only the part shown changes.
//
// Pixels holds only the part of the placed picture that this window shows (Picture, in client coordinates): its width
// times its height pixels, red, green, blue, alpha, the rows from the top. The rest of the client area has no picture
// (alpha 0).

struct UnderlayImage
{
  int                         ClientWidth ;         // the client area it was prepared for
  int                         ClientHeight ;
  UnderlayRect                Area ;                // the text area it was prepared for (client coordinates)
  UnderlayRect                Place ;               // the picture's place (client coordinates; it may reach beyond
                                                    // the client area on any side)
  UnderlaySize                Size ;                // how it was placed there
  int                         Position ;            // (-1: not prepared)
  UnderlayRect                Placed ;              // the whole picture as placed there; empty when there is none
  UnderlayRect                Picture ;             // the part of it held in Pixels; empty when there is none
  std::vector<unsigned char>  Pixels ;

  UnderlayImage () : ClientWidth (0), ClientHeight (0), Size (UnderlaySize::Fit), Position (-1)
  {
    Area.Left = Area.Top = Area.Right = Area.Bottom = 0 ;
    Place = Area ;
    Placed = Area ;
    Picture = Area ;
  }
} ;

// Prepares Image for a client area ClientWidth x ClientHeight whose text area is Area (client coordinates). The
// picture (a bitmap as UnderlayScale takes it) is placed in Place with UnderlayPlace (Size, Position, the picture's
// size, Place's size) and moved by Place's left and top: Placed. The part of Placed inside Area, with Area first clipped
// to the client area, is Picture; its pixels are worked out with UnderlayScalePart, with Alpha, so that each is the pixel
// the whole placed picture has there. Returns true when there is a part to show. Without one (no bitmap, a side of the
// picture or of Place 0 or less, the clipped area empty, the placed picture not reaching into it, or no memory for the
// pixels) it returns false, and Image records the client size, the area, the place, the size and the position with an
// empty Picture and no pixels; Placed is recorded whenever the picture could be placed, and is empty otherwise.
bool UnderlayPrepare (UnderlayImage *Image, int ClientWidth, int ClientHeight, const UnderlayRect &Area,
                      const UnderlayRect &Place, const unsigned char *Bits, int PictureWidth, int PictureHeight,
                      UnderlaySize Size, int Position, unsigned char Alpha) ;

// Another strength for a prepared image. Its red, green and blue do not depend on the strength, so that a picture need
// not be scaled again for it, which with a large one takes far longer than setting the alphas. UnderlayPreparedFor:
// whether Image was prepared for just this client area, text area, place, size and position; then, with the same
// picture, UnderlaySetAlpha makes it what UnderlayPrepare would make with that Alpha (UnderlayFadeColumns below sets
// the alphas of a picture beside the text). Nothing is done without a picture.
bool UnderlayPreparedFor (const UnderlayImage &Image, int ClientWidth, int ClientHeight, const UnderlayRect &Area,
                          const UnderlayRect &Place, UnderlaySize Size, int Position) ;
void UnderlaySetAlpha (UnderlayImage *Image, unsigned char Alpha) ;

//------------------------------------------------------------------------------------------------------------------------
// The current line and the selections. The picture is held back on whole rows of text: in the editor every row of the
// caret's line and every row that holds a part of a selection, in the message pane every row that holds a part of a
// selection (the editor measures them: UnderlayMeasureRows in pvunderlaygui.h). Nothing is drawn over the picture for
// it: the picture's own alpha is lowered on those rows, and fades back to its normal value over a number of pixel rows
// above and below them. The rows are kept as ranges of the window's pixel rows (UnderlayRows); the alpha of every pixel
// copied to a pixel row is multiplied by that row's factor (UnderlayRowFactor) as the rows are copied
// (UnderlayCopyRows below). The picture's own pixels are not changed.
//
// UnderlayRows holds at most UnderlayRowCapacity ranges, each with Top inside and Bottom outside, in the order of their
// tops, none overlapping or touching another (one's Bottom below the next one's Top). UnderlayRowsAdd adds a range:
//   - a range with Bottom <= Top adds nothing;
//   - the new range and every range it overlaps or touches (Top <= that one's Bottom and that one's Top <= Bottom)
//     become one range, from the smallest of their tops to the largest of their bottoms;
//   - when that leaves more than UnderlayRowCapacity ranges, the two neighbors with the smallest gap between them (the
//     lower one's Top minus the upper one's Bottom; the uppermost pair among equals) become one range, from the upper
//     one's Top to the lower one's Bottom. So a merge only ever holds the picture back on more rows, never on fewer.
//
// The factor of pixel row Y, with Line the hold-back on a full row (UnderlayLine, percent; below 0 counts as 0, above
// 100 as 100) and Fade the fade's distance in pixel rows (below 0 counts as 0). d is 0 for a row inside a range, else
// the distance from the nearest range: Top - Y for a range below Y, Y - Bottom + 1 for a range above it (the first
// pixel row outside a range is at distance 1). With n = Fade + 1, for d from 0 to Fade the factor is N / M:
//
//     M = 100 n^3        N = 100 n^3 - Line (n^3 - d^2 (3 n - 2 d))
//
// that is 1 - Line / 100 times (1 - s), with s = t^2 (3 - 2 t) and t = d / n: a smooth step, so that the hold-back is
// Line on a full row and falls to nothing just beyond the fade with no visible edge where it starts or ends. Since s
// rises with d, the nearest range gives the largest hold-back where two fades meet. For d beyond Fade, with no ranges,
// or with Line 0, the factor is 1. A pixel's alpha A becomes A N / M rounded (the nearest whole number, halves up).

const int UnderlayRowCapacity = 16 ;

struct UnderlayRowRange
{
  int         Top ;
  int         Bottom ;
} ;

struct UnderlayRows
{
  int               Count ;
  UnderlayRowRange  Ranges [UnderlayRowCapacity] ;

  UnderlayRows () : Count (0) {}
} ;

void UnderlayRowsAdd (UnderlayRows *Rows, int Top, int Bottom) ;

// whether two sets hold the same ranges
bool UnderlaySameRows (const UnderlayRows &a, const UnderlayRows &b) ;

// The factor of pixel row Y as above: true, with *Numerator and *Denominator (N and M), when it is not 1; false when
// it is 1 (the row is copied as it is). Rows may be NULL (no ranges).
bool UnderlayRowFactor (const UnderlayRows *Rows, int Fade, int Line, int Y, unsigned long long *Numerator,
                        unsigned long long *Denominator) ;

// Scintilla's function, the memory part: Window is the rectangle Scintilla asks for (client coordinates) and Out its
// pixels, (Window.Right - Window.Left) a row, rows from the top, four bytes each. The pixels of Window that the
// picture covers are copied from Image to their places in Out; the rest of Out is left as it is (Scintilla gives it
// all zero: no picture). Returns false, with Out untouched, when Window is empty or does not touch the picture.
// With Rows, Fade and Line (the current line and the selections, above; Window's rows are the window's pixel rows) the
// alpha of each pixel copied to a pixel row whose factor is not 1 is that factor times the image's alpha of the pixel,
// rounded as above; red, green and blue are copied as they are. A row whose factor is 1 is copied as without Rows.
bool UnderlayCopyRows (const UnderlayImage &Image, const UnderlayRect &Window, unsigned char *Out,
                       const UnderlayRows *Rows = NULL, int Fade = 0, int Line = 0) ;

//------------------------------------------------------------------------------------------------------------------------
// The strength: how opaque the picture is shown over the text's background, in percent.

// the alpha for a strength: 255 * Strength / 100, rounded; a strength below 0 counts as 0, above 100 as 100
int UnderlayAlpha (int Strength) ;

// The strength across a picture beside the text: it fades in at the picture's left edge, has the strength in effect where
// the text is, and, in the editor, more than that in the space right of the text. Alphas gets one alpha for each
// column j = 0 to Width - 1 of the destination (Width at least 1). Strength is the strength in effect (a, percent; below
// 0 counts as 0, above 100 as 100); Edge is where the file's text ends, in pixels from the destination's left (any
// value); Strong is true for the editor, false for the message pane.
//
// In whole numbers: a position across the picture is in thousandths of a column, P = 1000 j for column j, so that the
// picture is 1000 Width wide; a strength S is in hundredths of a percent. The text edge is E = 1000 Edge, made at least
// 160 Width and at most 1000 Width. The strength is linear between these points (P, S):
//
//   (0, 14 a)   (160 Width, 100 a)   (E, 100 a)   (Q, the smaller of 290 a and 10000)   (1000 Width, the smaller of 330 a
//   and 10000), with Q the smaller of E + 250 Width and 999 Width;
//
// the last two only when Strong and E < 970 Width, else the last point is (1000 Width, 100 a). A column's P lies
// between two neighboring points P0 < P1 (a pair with P0 = P1 is passed over; P on a point takes the pair that ends
// there); S = S0 + (S1 - S0) (P - P0) / (P1 - P0), and its alpha is 255 S / 10000, rounded once: the nearest whole
// number, halves up, of 255 (S0 (P1 - P0) + (S1 - S0) (P - P0)) over 10000 (P1 - P0).
void UnderlayColumnAlphas (int Strength, int Width, int Edge, bool Strong, unsigned char *Alphas) ;

// That strength put into a prepared image (UnderlayPrepare above): the alpha of every pixel of each column of
// the part held is set from UnderlayColumnAlphas (Strength, the placed picture's width, Edge - the placed picture's
// left, Strong), each column taken by its place across the whole placed picture, so that two parts of one picture are
// as strong as each other in the same column; Edge in client coordinates. The red, green and blue bytes are not
// changed. Nothing is done without a picture.
void UnderlayFadeColumns (UnderlayImage *Image, int Strength, int Edge, bool Strong) ;

//------------------------------------------------------------------------------------------------------------------------
// The text stays readable. A picture that is bright behind a light text, or dark behind a dark one, takes contrast from
// it. The pixels that would take too much are shown weaker than the strength says, and only those: all the rest of the
// picture is as strong as it is set.
//
// Contrast is the contrast ratio of two colors as WCAG 2 defines it. What the text keeps is MinContrast, or the contrast
// it has with Back, its own background, where that is less. For a dark text that is not enough: between two dark colors
// the ratio says more than the eye sees, and black on a gray of 89, which has a contrast of 3, can hardly be read beside
// the white of the page. So a text that is darker than its background keeps a distance from it as well: in relative
// luminance the background stays lighter than the text by 0.1 (MinContrast - 1), or is as light as Back where that is
// less. Black on white with a MinContrast of 3 has nothing darker behind it than a gray of 124.
//
// Under a pixel of the color P with the strength s (0 to 1) the background is Back + s (P - Back), and the limit of P is
// the largest s up to which the text keeps all that. Of all colors, white has the smallest limit for a text that is
// lighter than its background, and black for any other.
//
// A pixel is not just cut off at its limit, which would make all that is bright equally bright: a sky would lose its
// clouds. With x the strength as a part of the pixel's own limit, and X the same for the color with the smallest limit, a
// pixel is as strong as it is set when x is at most 0.6, or X at most 1. Else it gets this part of its limit:
//
//     0.6 + (x - 0.6) / (1 + c (x - 0.6))        with c = 1 / 0.4 - 1 / (X - 0.6)
//
// which goes on from 0.6 without a bend, rises with x all the way, and is 1 for x = X.
//
// UnderlayFindLimits works out the limits for two colors and a contrast; nothing when they are the ones Limits has. With
// a contrast of 1 or less, or with a text that cannot be told from its background, there are none. They are kept for
// every 16th value of red, green and blue, and read in between from there.
//
// UnderlayKeepLimits lowers the alphas of a prepared image, which were set just before (UnderlayPrepare, UnderlaySetAlpha
// or UnderlayFadeColumns). AtText is the largest alpha there is where text is: a larger one stands in the space right of
// the text (UnderlayFadeColumns with Strong), where a pixel gets back what it would lose at the text, the more the larger
// its alpha is, and all of it at 255. Without such a space AtText is 255. The red, green and blue bytes are not changed.
// It returns the number of pixels that have lost more than an eighth of their alpha.
struct UnderlayLimits
{
  COLORREF                    Text ;
  COLORREF                    Back ;
  double                      MinContrast ;         // 0: nothing worked out yet
  bool                        Lighter ;             // the text is lighter than its background
  std::vector<unsigned short> Loads ;               // 1 / limit, in 1024ths, by red, green and blue; empty: no limits
  unsigned                    Most ;                // the largest of them

  UnderlayLimits () : Text (0), Back (0), MinContrast (0.0), Lighter (false), Most (0) {}
} ;

void UnderlayFindLimits (UnderlayLimits *Limits, COLORREF Text, COLORREF Back, double MinContrast) ;
size_t UnderlayKeepLimits (UnderlayImage *Image, const UnderlayLimits &Limits, int AtText) ;

//------------------------------------------------------------------------------------------------------------------------
// The room a text would have were its window taller. The picture's place under a file's text is the text area as it
// would be with no message pane under the window, which is the window made Room pixels taller. A taller window may
// need no vertical scroll bar where the shorter one has one (a text that just fits), and with that bar gone its text
// area is wider as well; so the client area of the taller window is worked out, not read off the window as it is.
//
// Scintilla shows a vertical scroll bar when it may (VAllowed) and the text has more display lines (Lines) than whole
// lines fit in the client area's height (the height / LineHeight, rounded down). It shows a horizontal one when it may
// (HAllowed: never with word wrap) and the widest line (ScrollWidth) is at least as wide as the text area, which is the
// client area's width less Margins. Each bar takes its size (VWidth, HHeight) off the client area, which can bring the
// other bar on.
//
// UnderlayTallerClient: with Room 0 or less, or a LineHeight of 0 or less (nothing can be worked out), *Width and
// *Height are the client area as it is, Room higher when Room is above 0. Else the size to share is the client area as
// it is plus the bars shown now, and Room more in height; it starts with no bar; then, as often as something changes,
// each bar that is needed for the client area as it then stands is added. *Width and *Height get the client area left.

struct UnderlayBars
{
  int         ClientWidth ;                         // the client area now
  int         ClientHeight ;
  bool        VShown ;                              // a vertical scroll bar is shown now
  bool        HShown ;                              // a horizontal one is
  int         VWidth ;                              // the width a vertical scroll bar has, or would have
  int         HHeight ;                             // the height of a horizontal one
  bool        VAllowed ;
  bool        HAllowed ;
  long long   Lines ;
  int         LineHeight ;
  int         ScrollWidth ;
  int         Margins ;
} ;

void UnderlayTallerClient (const UnderlayBars &Bars, int Room, int *Width, int *Height) ;

// The lines of a text with the most columns, most first, the lower line number first among equals; at most Count of
// them (all lines when there are fewer). A line's columns: every character counts one, a tab moves on to the next
// multiple of TabWidth (a TabWidth below 1 counts as 1); with Utf8 a byte 0x80 to 0xBF (the continuation of a
// character) counts nothing, otherwise every byte is a character. Lines end at "\r\n", "\r" or "\n", which count
// nothing; the text after the last line end is a line too (line numbers from 0). This lays nothing out: it finds the
// lines whose width the editor then measures.
struct UnderlayLineColumns
{
  size_t      Line ;
  size_t      Columns ;
} ;
void UnderlayWidestLines (const char *Text, size_t Length, int TabWidth, bool Utf8, size_t Count,
                          std::vector<UnderlayLineColumns> *Lines) ;

// How long to wait before the picture of a running render is copied again, in ms, when the last copy took Took ms: ten times as long, so that no more
// than a tenth of the time goes into it, and thirty times when it took more than a tenth of a second, which somebody who writes notices; but at least
// 200 ms, and a minute at most.
unsigned UnderlayPause (unsigned Took) ;

//------------------------------------------------------------------------------------------------------------------------
// The settings ([RenderWindow] in pvengine.ini, beside the render window's Placement)

enum UnderlayPanes
{
  upOff = 0,
  upEditor = 1,
  upMessages = 2,
  upBoth = 3
} ;

struct UnderlaySettings
{
  int         Panes ;                               // [RenderWindow] Underlay: UnderlayPanes; default upBoth
  int         Strength ;                            // UnderlayStrength: percent, 0 to 100; default 75
  int         Size ;                                // UnderlaySize: UnderlaySize, 0 to 2; default 0 (fit)
  int         Position ;                            // UnderlayPosition: UnderlayPosition, 0 to 8; default 5 (at the right)
  int         Line ;                                // UnderlayLine: how far the picture is held back on the current line
                                                    // and on selected lines, percent 0 to 100; default 75
  int         MinContrast ;                         // UnderlayMinContrast: tenths, 10 to 210; default 30 (10: no limit). The
                                                    // picture is limited for the plain text (UnderlayKeepLimits); other
                                                    // colors are darkened or lightened over the picture by Scintilla
  int         HideRenderWindow ;                    // UnderlayHideRenderWindow: 0 or 1; default 0
  int         LineFade ;                            // UnderlayLineFade: the fade above and below those lines, in text
                                                    // rows (each SCI_TEXTHEIGHT pixels), 0 to 10; default 2 (0: a hard edge)
} ;

// the defaults above
UnderlaySettings UnderlayDefaults (void) ;

// each value outside its range (as listed above) replaced by its default
UnderlaySettings UnderlayChecked (const UnderlaySettings &s) ;

// whether all values of two settings are the same
bool UnderlaySameSettings (const UnderlaySettings &a, const UnderlaySettings &b) ;

// The settings as the settings file holds them: the numbers of those keys of [RenderWindow] that are in it.
// UnderlayKeyNames are the keys to look for, with a NULL after the last.
//
// UnderlayFromKeys: a key that is not there gives the default, a value outside its range too. With neither UnderlaySize
// nor UnderlayPosition there, UnderlayPlacement gives both, if it is there (it is what versions wrote that had four
// placements to choose from): 0 fit, 1 fill and 2 actual in the middle, 3 fit at the right, anything else the defaults.
//
// UnderlayChangedKeys: the keys to write when the settings change from Old to New: those of the values that differ (a
// setting that was never changed stays out of the file), and the size and the position together when either of them
// differs, since with one of them in the file UnderlayPlacement gives neither any more. UnderlayPlacement is never
// written.
typedef std::map<std::string, int> UnderlayKeys ;
extern const char * const UnderlayKeyNames [] ;
UnderlaySettings UnderlayFromKeys (const UnderlayKeys &Keys) ;
UnderlayKeys UnderlayChangedKeys (const UnderlaySettings &Old, const UnderlaySettings &New) ;

//------------------------------------------------------------------------------------------------------------------------
// The small window with these settings (pvunderlaydlg.cpp): what of it needs no window.

// What there is to see behind the text. The window has a line of text that says why nothing is seen, or parts of the
// picture weaker than its strength is set: UnderlaySightText gives the text for the first of these that is so, in this
// order, and an empty one when none is (or nothing is to be seen, Chosen being false, without high contrast).
struct UnderlaySight
{
  bool        HighContrast ;                        // Windows' high contrast is on: nothing is shown
  bool        Chosen ;                              // the picture is to be shown behind the text of a pane
  bool        Picture ;                             // there is a picture
  bool        FileOutside ;                         // the editor is to show it, but the file in view does not belong to it
  bool        Dimmed ;                              // bright parts of it are weaker, for a light text (UnderlayKeepLimits)
  bool        Lightened ;                           // dark parts of it are, for a dark one (both: each in a pane of its own)
} ;
std::string UnderlaySightText (const UnderlaySight &Sight) ;

// Whether a key pressed in the window is the program's, which then acts on it as it does in the main window: the
// function keys, and every key with Ctrl (but for what changes or selects text, see KeyBeside in cmedit\keymap.h). The
// others are the window's own: Alt with a letter goes to its labels, Tab, the arrow keys, Enter, Space and Esc to its
// controls.
bool UnderlayKeyOfProgram (UINT Key, bool Ctrl) ;

// What a change of the settings from Old to New does to the render window. UnderlayHideRenderWindow keeps it hidden while
// its picture is on show behind the text. OnShow: that is so after the change; Visible: the render's window is on the
// screen; KeptBack: it was kept hidden, and is to come back when it no longer is to be, or, if it is Visible all the same, as
// that of a real-time render is, to be there for good then. Only a change of the panes or of
// UnderlayHideRenderWindow does anything: a picture that is gone because its strength is 0 says nothing about the window,
// and a window that the user has had shown stays.
enum UnderlayWindowStep { uwsNone, uwsShow, uwsHide } ;
UnderlayWindowStep UnderlayRenderWindowStep (const UnderlaySettings &Old, const UnderlaySettings &New, bool OnShow, bool Visible,
                                             bool KeptBack) ;

// The position to which an arrow key (VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN) leads from Position: the next one in that
// direction, at the edge none (Position), and with any other key none.
int UnderlayPositionMoved (int Position, UINT Key) ;

const char *UnderlayPositionName (int Position) ;           // "Top left"

// the mark on the button of a position: a square with this side, standing in Inside where the picture stands in the
// text's room (UnderlayPlace)
RECT UnderlayPositionMark (int Position, const RECT &Inside, int Side) ;

// Where the window (Width x Height) opens the first time: over the text's area Text, at the end of it that the picture
// leaves free, which is the left one for a position at the right, else the right one; Margin away from that end and from
// the top.
RECT UnderlayWindowFirst (const RECT &Text, int Position, int Width, int Height, int Margin) ;

// A window moved to lie wholly in a monitor's work area, no farther than need be; one that is larger begins at the left
// or at the top of it, so that its caption can be reached. Returns whether it was moved.
bool UnderlayWindowInside (RECT *Where, const RECT &Work) ;

//------------------------------------------------------------------------------------------------------------------------
// Whose picture it is. A picture belongs to the render that made it: its main scene and the files it read. An editor
// window shows the picture only while its file is one of those; the message pane shows it whatever its owner.
//
// Files are compared by their key, the form in which the render's session records the files it reads
// (vfeWinSession::TestAccessAllowed, vfe\win\vfeplatform.cpp), compared as exact strings:
//
//   UnderlayFileKey (Name)     GetFullPathName of Name into a buffer of _MAX_PATH characters, which fails when it
//                              returns 0 or more than the buffer's size, or gives no file part or one at the start of
//                              the buffer; then GetLongPathName of that into a buffer of _MAX_PATH characters, which
//                              fails unless it returns 1 to _MAX_PATH - 1 (a file that does not exist fails here); then
//                              UnderlayKeyText of the result. A NULL or empty name, or either call failing, gives the
//                              empty key: such a file (a new file with no name, say) belongs to no picture.
//   UnderlayKeyText (Long)     the name with every character lower-cased by the C library's _strlwr, which in the C
//                              locale the program runs in changes A to Z only.

std::string UnderlayKeyText (const char *LongName) ;
std::string UnderlayFileKey (const char *Name) ;

// A render that was started (the job): its main scene's key, and the keys of the files whose text has changed in the
// editor since it started. A file that was open with unsaved changes when it started counts as changed from the start:
// the render read the file as it is on disk. Files changed on disk by another program are not looked at.
struct UnderlayJob
{
  unsigned                Id ;                      // counts the renders started; 0: none yet
  std::string             Main ;
  std::set<std::string>   Changed ;
  bool                    Running ;

  UnderlayJob () : Id (0), Running (false) {}
} ;

// The owner of the picture the render window holds: the job that made it, as it was taken over. Generation is the
// picture's (UnderlayPictureGeneration in pvunderlaygui.h: it moves when, and only when, a render's display takes the
// picture over). Read holds the keys of the files the job read, once they are known (ReadKnown).
struct UnderlayOwner
{
  bool                    Valid ;                   // false until the first UnderlayOwnerFollow
  unsigned                Generation ;
  unsigned                Job ;                     // the Id of the job
  std::string             Main ;
  bool                    ReadKnown ;
  std::set<std::string>   Read ;
  std::set<std::string>   Changed ;

  UnderlayOwner () : Valid (false), Generation (0), Job (0), ReadKnown (false) {}
} ;

// Whether a file belongs to the job's picture-to-be, before the job has a picture (and so before it is the owner), as
// a render asks for its window: Key is not empty, Job has started (Id not 0), and Key is Job's main scene or is in
// ReadFiles (the files the session has read so far).
bool UnderlayJobHas (const UnderlayJob &Job, const std::set<std::string> &ReadFiles, const std::string &Key) ;

// Whether a file belongs to the owner's picture: Key is not empty and is the main scene's, or one of the files read
// once they are known. Until they are known only the main scene belongs to it. An owner not Valid has no files.
bool UnderlayOwnerHas (const UnderlayOwner &Owner, const std::string &Key) ;

// The earlier mark: the picture is earlier once the text of one of its files has changed in the editor after its
// render started, that is when a key in Changed belongs to it (UnderlayOwnerHas). As the files read become known a
// file changed before can come to belong to it, and the mark with it. Only a new owner (a new picture) clears it.
bool UnderlayOwnerEarlier (const UnderlayOwner &Owner) ;

// The owner brought up to date with the picture's Generation and the job in hand (the render started last):
//  - when Owner is not Valid or Generation is not its own, it becomes Job: Valid, Generation, Job's Id, Main and
//    Changed, and as files read ReadFiles when it is given (ReadKnown true), else none known (ReadKnown false); a Job
//    with Id 0 (no render started) takes no files read;
//  - else, while Owner is Job's (the same Id, not 0) and Job is Running, the files read are taken again from ReadFiles
//    when it is given, so that a file read late joins the picture;
//  - else nothing changes.
// Returns true when anything changed. UnderlayOwnerWantsReadFiles says whether ReadFiles would be used, so that the
// copy of the session's set is taken only then.
bool UnderlayOwnerWantsReadFiles (const UnderlayOwner &Owner, unsigned Generation, const UnderlayJob &Job) ;
bool UnderlayOwnerFollow (UnderlayOwner *Owner, unsigned Generation, const UnderlayJob &Job,
                          const std::set<std::string> *ReadFiles) ;

// The text of the file Key changed in the editor: Key goes into Job's Changed (when a render has started) and into
// Owner's (when it is Valid). An empty key changes nothing.
void UnderlayTextChanged (UnderlayJob *Job, UnderlayOwner *Owner, const std::string &Key) ;

}
// end of namespace povwin

#endif // POVRAY_WINDOWS_PVUNDERLAY_H
