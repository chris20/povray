//******************************************************************************
///
/// @file tests/windows/test_prefslayout.cpp
///
/// Tests of the places of all controls on the pages of the Preferences
/// (pvprefslayout.cpp).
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

#include "pvprefslayout.h"
#include "resource.h"

#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// the font of all dialogs of the program, at a scale
HFONT DialogFont (int dpi, bool bold)
{
  return (CreateFont (-MulDiv (8, dpi, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                      CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, "MS Shell Dlg")) ;
}

class Fonts
{
public:
  explicit Fonts (int dpi) : Dpi (dpi), m_Normal (DialogFont (dpi, false)), m_Bold (DialogFont (dpi, true)), Texts (m_Normal, m_Bold)
  {
    Screen.Measure = [this] (const std::string& text, bool bold, int width, int *across, int *down) { Texts.Measure (text, bold, width, across, down) ; } ;
    Screen.PartSize = [] (int, int *width, int *height) { *width = PrefPageWidth - PrefIndent ; *height = 100 ; } ;
  }

  ~Fonts ()
  {
    DeleteObject (m_Normal) ;
    DeleteObject (m_Bold) ;
  }

  // the size of a text in pixels
  SIZE Pixels (const std::string& text, bool bold, int width) const
  {
    HDC dc = CreateCompatibleDC (NULL) ;
    HGDIOBJ before = SelectObject (dc, bold ? m_Bold : m_Normal) ;
    RECT r = { 0, 0, width > 0 ? width : 0x7fff, 0 } ;
    DrawText (dc, text.c_str (), -1, &r, DT_CALCRECT | (width > 0 ? DT_WORDBREAK : DT_SINGLELINE)) ;
    SelectObject (dc, before) ;
    DeleteDC (dc) ;
    SIZE size = { r.right, r.bottom } ;
    return (size) ;
  }

  int                   Dpi ;

private:
  HFONT                 m_Normal ;
  HFONT                 m_Bold ;

public:
  PrefFonts             Texts ;
  PrefScreen            Screen ;
} ;

const int               Scales [] = { 96, 120, 144, 192, 240 } ;
const int               Widths [] = { PrefPageWidth, PrefPageWidth + 60, 2 * PrefPageWidth } ;

const char *KindName (PrefPieceKind kind)
{
  static const char *names [] = { "title", "sentence", "label", "check", "radio", "combo", "edit", "arrows", "slider", "percent", "path", "text", "button",
                                  "place", "part" } ;
  return (names [kind]) ;
}

bool Overlap (const PrefPiece& a, const PrefPiece& b)
{
  return (a.X < b.X + b.Width && b.X < a.X + a.Width && a.Y < b.Y + b.Height && b.Y < a.Y + a.Height) ;
}

}

// every row of the table is on its page, with the pieces of its kind, each with a number of its own, in the order of the table
TEST_GROUP (PreferencesLayoutPieces)
{
  Fonts                 fonts (96) ;

  for (int page = 0 ; page < ppCount ; page++)
  {
    std::vector<PrefPiece> pieces ;
    PrefLayOut (page, PrefPageWidth, fonts.Screen, pieces) ;
    std::map<int, std::vector<PrefPiece>> rows ;
    std::set<int> ids ;
    int last = -1 ;
    for (const PrefPiece& piece : pieces)
    {
      CHECK_CONTEXT ("%s, %s %d \"%s\"", PrefPageName (page).c_str (), KindName (piece.Kind), piece.Id, piece.Text.c_str ()) ;
      CHECK (ids.insert (piece.Id).second) ;
      CHECK (piece.Row >= last) ;
      last = piece.Row ;
      rows [piece.Row].push_back (piece) ;
      if (piece.Kind == peTitle || piece.Kind == peSentence)
        CHECK (piece.Id >= PrefTextFirst && piece.Id <= PrefTextLast) ;
      else
        CHECK_EQ (PrefRowOf (piece.Id), piece.Row) ;
    }
    for (int r = PrefFirstRow (page) ; r < PrefFirstRow (page + 1) ; r++)
    {
      const PrefRow& row = PrefRows [r] ;
      std::string kinds ;
      for (const PrefPiece& piece : rows [r])
        kinds += std::string (kinds.empty () ? "" : " ") + KindName (piece.Kind) ;
      std::string expected ;
      switch (row.Kind)
      {
        case pkGroup :   expected = "title" ; break ;
        case pkNote :    expected = "sentence" ; break ;
        case pkCheck :   expected = "check" ; break ;
        case pkRadio :   expected = "radio radio radio" ; break ;
        case pkCombo :   expected = "label combo" ; break ;
        case pkNumber :  expected = "label edit arrows" ; break ;
        case pkSlider :  expected = "label slider percent" ; break ;
        case pkText :    expected = std::string (*row.Label != '\0' ? "label " : "") + ((row.Flags & prField) != 0 ? "path" : "text") ; break ;
        case pkButton :  expected = "button" ; break ;
        case pkPlaces :  expected = "label place place place place place place place place place" ; break ;
        case pkPart :    expected = "part" ; break ;
        case pkInner :   break ;
      }
      if (row.Note != NULL)
        expected += " sentence" ;
      CHECK_CONTEXT ("%s, row %d \"%s\"", PrefPageName (page).c_str (), r, row.Label) ;
      CHECK_EQ (kinds, expected) ;
    }
  }
}

// Nothing overlaps, nothing is cut off, and labels are level with their fields: on every page, at each scale, as narrow as the window
// can be and wider.
TEST_GROUP (PreferencesLayoutPlaces)
{
  for (int scale : Scales)
  {
    Fonts               fonts (scale) ;
    for (int page = 0 ; page < ppCount ; page++)
      for (int width : Widths)
      {
        std::vector<PrefPiece> pieces ;
        int height = PrefLayOut (page, width, fonts.Screen, pieces) ;
        int bottom = 0 ;
        for (size_t i = 0 ; i < pieces.size () ; i++)
        {
          const PrefPiece& p = pieces [i] ;
          CHECK_CONTEXT ("%d dpi, width %d, %s, %s %d \"%s\" at %d,%d %dx%d", scale, width, PrefPageName (page).c_str (), KindName (p.Kind), p.Id,
                         p.Text.c_str (), p.X, p.Y, p.Width, p.Height) ;
          CHECK (p.X >= 0 && p.Y >= 0 && p.Width > 0 && p.Height > 0) ;
          CHECK (p.X + p.Width <= width) ;
          CHECK (p.Y + p.Height <= height) ;
          bottom = p.Y + p.Height > bottom ? p.Y + p.Height : bottom ;
          // only a title stands at the edge of the page
          CHECK (p.Kind == peTitle ? p.X == 0 : p.X >= PrefIndent) ;
          for (size_t j = 0 ; j < i ; j++)
            if (!(p.Kind == peArrows && j == i - 1))
              CHECK (!Overlap (p, pieces [j])) ;

          // the place in pixels, as the dialog manager works it out
          int across = fonts.Texts.AcrossToPixels (p.X + p.Width) - fonts.Texts.AcrossToPixels (p.X) ;
          int down = fonts.Texts.DownToPixels (p.Y + p.Height) - fonts.Texts.DownToPixels (p.Y) ;
          switch (p.Kind)
          {
            case peTitle :
            case peSentence :
                 CHECK (fonts.Pixels (p.Text, p.Kind == peTitle, across).cy <= down) ;
                 CHECK (fonts.Pixels (p.Text, p.Kind == peTitle, across).cx <= across) ;
                 break ;

            case peLabel :
            {
                 CHECK (p.Text [p.Text.size () - 1] == ':') ;
                 CHECK (fonts.Pixels (p.Text, false, 0).cx <= across) ;
                 CHECK (fonts.Pixels (p.Text, false, 0).cy <= down) ;
                 // its field is the next piece, in the same row behind it
                 const PrefPiece& field = pieces [i + 1] ;
                 CHECK_EQ (field.Row, p.Row) ;
                 CHECK (field.X >= p.X + p.Width + 3) ;
                 CHECK_EQ (p.Y, field.Y + 2 + (field.Kind == peText ? -5 : 0)) ;
                 break ;
            }

            case peCheck :
            case peRadio :
            {
                 // the box is 13 pixels at 100%, and there is a gap before the text
                 int text = across - MulDiv (17, scale, 96) ;
                 if (p.Height == 10)
                   CHECK (fonts.Pixels (p.Text, false, 0).cx <= text) ;
                 else
                   CHECK (fonts.Pixels (p.Text, false, text).cy <= down) ;
                 break ;
            }

            case peButton :
                 CHECK (fonts.Pixels (p.Text, false, 0).cx + MulDiv (12, scale, 96) <= across) ;
                 break ;

            case peCombo :
                 for (const std::string& choice : PrefSplit (PrefRows [p.Row].Choices))
                   CHECK (fonts.Pixels (choice, false, 0).cx + MulDiv (17 + 8, scale, 96) <= across) ;
                 break ;

            case peEdit :
                 CHECK (fonts.Pixels (std::to_string (PrefRows [p.Row].Low), false, 0).cx + MulDiv (16 + 6, scale, 96) <= across) ;
                 CHECK (fonts.Pixels (std::to_string (PrefRows [p.Row].High), false, 0).cx + MulDiv (16 + 6, scale, 96) <= across) ;
                 break ;

            case peArrows :
                 CHECK (pieces [i - 1].Kind == peEdit && p.Y == pieces [i - 1].Y && p.X + p.Width == pieces [i - 1].X + pieces [i - 1].Width) ;
                 break ;

            case pePercent :
                 CHECK (fonts.Pixels ("100%", false, 0).cx <= across) ;
                 break ;

            default :
                 break ;
          }
        }
        CHECK_CONTEXT ("%d dpi, width %d, %s: height %d", scale, width, PrefPageName (page).c_str (), height) ;
        CHECK_EQ (height, bottom) ;
        // no page is more than twice as high as the window
        CHECK (height < 500) ;
      }
  }
}

// the fields of a group stand below each other, the distances between rows are even, and a gap is above each title
TEST_GROUP (PreferencesLayoutRows)
{
  Fonts                 fonts (96) ;

  for (int page = 0 ; page < ppCount ; page++)
  {
    std::vector<PrefPiece> pieces ;
    PrefLayOut (page, PrefPageWidth, fonts.Screen, pieces) ;
    int fields = -1 ;
    int combos = -1 ;
    int bottom = 0 ;
    for (size_t i = 0 ; i < pieces.size () ; i++)
    {
      const PrefPiece& p = pieces [i] ;
      const PrefRow& row = PrefRows [p.Row] ;
      CHECK_CONTEXT ("%s, %s %d \"%s\" at %d,%d", PrefPageName (page).c_str (), KindName (p.Kind), p.Id, p.Text.c_str (), p.X, p.Y) ;
      if (p.Kind == peTitle)
      {
        CHECK_EQ (p.Y, i == 0 ? 0 : bottom + 10) ;
        fields = combos = -1 ;
      }
      else if (i > 0 && p.Row != pieces [i - 1].Row && (row.Flags & prBeside) == 0)
        // (a label stands lower than its field)
        CHECK_EQ (p.Y, bottom + 4 + (p.Kind == peLabel ? 2 : p.Kind == peText ? 3 : 0)) ;
      if ((p.Kind == peEdit || p.Kind == peCombo || p.Kind == peSlider || p.Kind == pePath) && (row.Flags & prBeside) == 0)
      {
        CHECK (fields < 0 || p.X == fields) ;
        fields = p.X ;
      }
      if (p.Kind == peCombo && (row.Flags & prBeside) == 0)
      {
        CHECK (combos < 0 || p.Width == combos) ;
        combos = p.Width ;
      }
      if ((row.Flags & prBeside) != 0 && p.Kind != peSentence)
        CHECK (p.Y < bottom) ;
      bottom = p.Y + p.Height > bottom ? p.Y + p.Height : bottom ;
    }
  }
}

// What is to stand beside the control before it has room there at every scale. (Without the room it would begin a new row.)
TEST_GROUP (PreferencesLayoutBeside)
{
  int                   beside = 0 ;

  for (int scale : Scales)
  {
    Fonts fonts (scale) ;
    for (int page = 0 ; page < ppCount ; page++)
    {
      std::vector<PrefPiece> pieces ;
      PrefLayOut (page, PrefPageWidth, fonts.Screen, pieces) ;
      for (size_t i = 1 ; i < pieces.size () ; i++)
      {
        const PrefPiece& p = pieces [i] ;
        const PrefPiece& before = pieces [i - 1] ;
        if ((PrefRows [p.Row].Flags & prBeside) == 0 || p.Kind == peSentence || p.Row == before.Row)
          continue ;
        CHECK_CONTEXT ("%d dpi, %s, \"%s\" at %d,%d", scale, PrefPageName (page).c_str (), PrefName (PrefRows [p.Row]).c_str (), p.X, p.Y) ;
        CHECK (p.Y < before.Y + before.Height) ;
        CHECK (p.X > before.X) ;
        beside++ ;
      }
    }
  }
  CHECK_EQ (beside % (int) (sizeof (Scales) / sizeof (Scales [0])), 0) ;
  CHECK (beside > 0) ;
  // the size of the picture behind the text and the place it is shown in, as in its small window
  CHECK ((PrefRows [PrefRowOf (pcBehindSize)].Flags & prBeside) != 0) ;
}

// rows that have no place now, and choices that only the running program knows
TEST_GROUP (PreferencesLayoutAsked)
{
  Fonts                 fonts (96) ;
  std::vector<PrefPiece> all, some ;

  int height = PrefLayOut (ppGeneral, PrefPageWidth, fonts.Screen, all) ;
  fonts.Screen.Shown = [] (const PrefRow& row) { return (row.Id != pcTooltips) ; } ;
  CHECK_EQ (PrefLayOut (ppGeneral, PrefPageWidth, fonts.Screen, some), height - 14) ;
  CHECK_EQ (some.size (), all.size () - 1) ;

  PrefLayOut (ppPermissions, PrefPageWidth, fonts.Screen, all) ;
  fonts.Screen.Choices = [] (const PrefRow& row)
  {
    return (row.Id == pcCamera ? std::vector<std::string> (1, "A camera with a rather long name, longer than any other") : std::vector<std::string> ()) ;
  } ;
  PrefLayOut (ppPermissions, PrefPageWidth, fonts.Screen, some) ;
  CHECK_EQ (all.size (), some.size ()) ;
  int before = 0, after = 0 ;
  for (size_t i = 0 ; i < all.size () ; i++)
    if (all [i].Id == pcCamera)
    {
      before = all [i].Width ;
      after = some [i].Width ;
    }
  CHECK (before > 0 && after > before) ;
  CHECK (after < PrefPageWidth) ;
}

// the arithmetic of the fonts is the dialog manager's
TEST_GROUP (PreferencesLayoutFonts)
{
  for (int scale : Scales)
  {
    CHECK_CONTEXT ("%d dpi", scale) ;
    Fonts fonts (scale) ;
    int across, down ;
    // 4 units are about the width of an average letter, 8 the height of a line
    CHECK_NEAR (fonts.Texts.AcrossToPixels (400), 600.0 * scale / 96, 60.0 * scale / 96) ;
    CHECK_NEAR (fonts.Texts.DownToPixels (800), 1300.0 * scale / 96, 130.0 * scale / 96) ;
    fonts.Texts.Measure ("Wrap long lines", false, 0, &across, &down) ;
    CHECK_EQ (down, 8) ;
    CHECK (across > 30 && across < 70) ;
    int one = across ;
    fonts.Texts.Measure ("&Wrap long lines", false, 0, &across, &down) ;
    CHECK_EQ (across, one) ;
    fonts.Texts.Measure ("Wrap long lines", false, one - 5, &across, &down) ;
    CHECK_EQ (down, 16) ;
    CHECK (across <= one - 5) ;
    fonts.Texts.Measure ("Wrap long lines", true, 0, &across, &down) ;
    CHECK (across > one) ;
  }
}
