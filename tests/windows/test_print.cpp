//******************************************************************************
///
/// @file tests/windows/test_print.cpp
///
/// Tests of the pages that the editor prints. They are drawn into a bitmap that stands for the paper, so no printer is
/// needed and none is used.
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

#include "cmedit/cmedit.h"
#include "cmedit/cscintilla.h"
#include "cmedit/dialogs.h"
#include "cmedit/eventhandlers.h"
#include "cmedit/msgsettings.h"
#include "cmedit/options.h"
#include "cmedit/settings.h"
#include "resource.h"

#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "check.h"

extern CodemaxColors    CJCColours ;                // settings.cpp: the built-in scheme for a dark window
extern CodemaxColors    DefaultColours ;            // ... and the one for a light window

// settings.cpp: how a text is printed
extern int              PrintPointSize ;
extern int              PrintUseBorder ;
extern int              PrintTopMargin ;
extern int              PrintLeftMargin ;
extern int              PrintBottomMargin ;
extern int              PrintRightMargin ;
extern bool             PrintUseColor ;
extern bool             PrintUseFancyText ;
extern bool             PrintUsePageNumbers ;
extern bool             PrintUseDateTime ;
extern bool             PrintUseFileName ;
extern bool             PrintMarginUnitsMetric ;

namespace
{

const COLORREF          White = RGB (255, 255, 255) ;

typedef std::vector<COLORREF> Pixels ;

// an A4 sheet with the resolution of the screen; each page is kept when it is finished
class Sheet
{
public:
  Sheet ()
  {
    BITMAPINFO  bi ;

    DC = CreateCompatibleDC (NULL) ;
    Inch = GetDeviceCaps (DC, LOGPIXELSX) ;
    Width = MulDiv (827, Inch, 100) ;
    Height = MulDiv (1169, Inch, 100) ;
    memset (&bi, 0, sizeof (bi)) ;
    bi.bmiHeader.biSize = sizeof (bi.bmiHeader) ;
    bi.bmiHeader.biWidth = Width ;
    bi.bmiHeader.biHeight = -Height ;
    bi.bmiHeader.biPlanes = 1 ;
    bi.bmiHeader.biBitCount = 32 ;
    Bitmap = CreateDIBSection (DC, &bi, DIB_RGB_COLORS, (void **) &Bits, NULL, 0) ;
    Old = SelectObject (DC, Bitmap) ;
    CHECK (Bitmap != NULL && GetDeviceCaps (DC, LOGPIXELSY) == Inch) ;
    Pages.clear () ;
    Begun = 0 ;
    Refuse = 0 ;
  }

  ~Sheet ()
  {
    SelectObject (DC, Old) ;
    DeleteObject (Bitmap) ;
    DeleteDC (DC) ;
  }

  static int WINAPI Begin (HDC)
  {
    memset (Bits, 0xff, (size_t) Width * Height * 4) ;
    if (++Begun != Refuse)
      return (1) ;
    SetLastError (ERROR_NOT_READY) ;
    return (0) ;
  }

  static int WINAPI End (HDC)
  {
    Pixels      page ((size_t) Width * Height) ;

    GdiFlush () ;
    for (size_t i = 0 ; i < page.size () ; i++)
      page [i] = RGB (Bits [i] >> 16 & 0xff, Bits [i] >> 8 & 0xff, Bits [i] & 0xff) ;
    Pages.push_back (page) ;
    return (1) ;
  }

  HDC         DC ;
  static int  Inch ;
  static int  Width ;
  static int  Height ;
  static int  Begun ;                               // how many pages were begun
  static int  Refuse ;                              // the page that cannot be begun
  static std::vector<Pixels> Pages ;                // those that were printed

private:
  HBITMAP     Bitmap ;
  HGDIOBJ     Old ;
  static DWORD *Bits ;
} ;

int                     Sheet::Inch ;
int                     Sheet::Width ;
int                     Sheet::Height ;
int                     Sheet::Begun ;
int                     Sheet::Refuse ;
std::vector<Pixels>     Sheet::Pages ;
DWORD                   *Sheet::Bits ;

// everything in the window that printing changes for itself, or could
std::vector<sptr_t> Look (CCodeMax *e)
{
  std::vector<sptr_t> look ;

  for (int style = 0 ; style <= STYLE_MAX ; style++)
    for (unsigned int get : { SCI_STYLEGETFORE, SCI_STYLEGETBACK, SCI_STYLEGETWEIGHT, SCI_STYLEGETITALIC, SCI_STYLEGETUNDERLINE,
                              SCI_STYLEGETSIZEFRACTIONAL })
      look.push_back (e->Send (get, style)) ;
  for (int marker = 0 ; marker <= MARKER_MAX ; marker++)
    look.push_back (e->Send (SCI_MARKERSYMBOLDEFINED, marker)) ;
  for (int indicator = 0 ; indicator <= INDICATOR_MAX ; indicator++)
    look.push_back (e->Send (SCI_INDICGETSTYLE, indicator)) ;
  for (unsigned int get : { SCI_EOLANNOTATIONGETVISIBLE, SCI_GETVIEWWS, SCI_GETVIEWEOL, SCI_GETXOFFSET, SCI_GETSCROLLWIDTH,
                            SCI_GETFIRSTVISIBLELINE, SCI_GETCURRENTPOS, SCI_GETANCHOR, SCI_GETMODIFY })
    look.push_back (e->Send (get)) ;
  return (look) ;
}

// an editor whose window is never shown, and what it prints
class Text
{
public:
  Text (const std::string &Content, TLanguage Language = tlNone)
  {
    Scintilla_RegisterClasses (GetModuleHandle (NULL)) ;
    Container = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 500, 300, NULL, NULL, GetModuleHandle (NULL), NULL) ;
    Edit = new CCodeMax (Container) ;
    strcpy (Edit->m_Tag.ShortName, "lines.pov") ;
    Edit->SetLanguage (Language) ;
    Edit->SetFontSpec ("Courier New", 1000, FW_NORMAL, false) ;
    Edit->Send (SCI_SETFONTQUALITY, SC_EFF_QUALITY_NON_ANTIALIASED) ;     // so that a letter has one color
    Edit->LoadText (Content) ;
    memset (&What, 0, sizeof (What)) ;
    SetRect (&What.Margin, 1000, 1000, 1000, 1000) ;
    What.PointSize = 9 ;
    What.FileName = Edit->m_Tag.ShortName ;
    Sheet       sheet ;                             // (it sets the size)
    PrintPaper  paper = { Sheet::Inch, Sheet::Inch, { 0, 0, Sheet::Width, Sheet::Height }, { 0, 0, Sheet::Width, Sheet::Height } } ;
    Paper = paper ;
  }

  ~Text ()
  {
    delete Edit ;
    DestroyWindow (Container) ;
  }

  // the pages are in Sheet::Pages then, and the window is as it was
  int Print (DWORD Flags = 0, int First = 0, int Last = 0, int Refuse = 0)
  {
    const std::vector<sptr_t> before = Look (Edit) ;
    Sheet       sheet ;

    Sheet::Refuse = Refuse ;
    What.DC = sheet.DC ;
    What.Flags = Flags | (Last != 0 ? CODEMAX_PRINT_PAGERANGE : 0) ;
    What.FirstPage = First ;
    What.LastPage = Last ;
    const int   pages = Edit->PrintPages (What, Paper, Sheet::Begin, Sheet::End) ;
    const DWORD error = GetLastError () ;
    CHECK (Look (Edit) == before) ;
    SetLastError (error) ;
    return (pages) ;
  }

  bool HasRoom (DWORD Flags = 0)
  {
    const std::vector<sptr_t> before = Look (Edit) ;
    Sheet       sheet ;

    What.DC = sheet.DC ;
    What.Flags = Flags ;
    const bool  room = Edit->HasRoomToPrint (What, Paper) ;
    CHECK (Look (Edit) == before) ;
    return (room) ;
  }

  CCodeMax        *Edit ;
  CodemaxPrintEx  What ;
  PrintPaper      Paper ;

private:
  HWND        Container ;
} ;

std::string Lines (int First, int Last)
{
  std::string text ;
  char        line [32] ;

  for (int i = First ; i <= Last ; i++)
  {
    sprintf (line, "line %03d\r\n", i) ;
    text += line ;
  }
  return (text) ;
}

// how many lines of text there are between two heights of a page: bands with ink in them, with white between
int TextLines (const Pixels &Page, int Top = 0, int Bottom = -1)
{
  int         lines = 0 ;
  bool        before = false ;

  for (int y = Top ; y < (Bottom < 0 ? Sheet::Height : Bottom) ; y++)
  {
    bool      ink = false ;
    for (int x = 0 ; x < Sheet::Width && !ink ; x++)
      ink = Page [(size_t) y * Sheet::Width + x] != White ;
    lines += ink && !before ;
    before = ink ;
  }
  return (lines) ;
}

int TextLines (void)
{
  int         lines = 0 ;

  for (const Pixels &page : Sheet::Pages)
    lines += TextLines (page) ;
  return (lines) ;
}

// where a page has ink
RECT Ink (const Pixels &Page)
{
  RECT        r = { Sheet::Width, Sheet::Height, 0, 0 } ;

  for (int y = 0 ; y < Sheet::Height ; y++)
  {
    for (int x = 0 ; x < Sheet::Width ; x++)
    {
      if (Page [(size_t) y * Sheet::Width + x] != White)
      {
        r.left = min (r.left, (LONG) x) ;
        r.top = min (r.top, (LONG) y) ;
        r.right = max (r.right, (LONG) x + 1) ;
        r.bottom = max (r.bottom, (LONG) y + 1) ;
      }
    }
  }
  return (r) ;
}

std::set<COLORREF> Colors (const Pixels &Page)
{
  std::set<COLORREF> colors (Page.begin (), Page.end ()) ;

  colors.erase (White) ;
  return (colors) ;
}

const char Scene [] =
  "// a sphere\r\n"
  "sphere { 12, 34 pigment { image_map { png \"wood.png\" } } }\r\n"
  "/* the end */\r\n" ;

}

TEST_GROUP (PrintPages)
{
  Text                  text (Lines (1, 150)) ;
  const int             pages = text.Print () ;

  CHECK (pages >= 2 && pages <= 5) ;
  CHECK_EQ ((int) Sheet::Pages.size (), pages) ;
  CHECK_EQ (Sheet::Begun, pages) ;
  CHECK_EQ (TextLines (), 150) ;                    // none lost where a page ends, and none printed twice
  for (const Pixels &page : Sheet::Pages)
  {
    const RECT          ink = Ink (page) ;
    CHECK (ink.left >= Sheet::Inch && ink.left <= Sheet::Inch + 8) ;
    CHECK (ink.top >= Sheet::Inch) ;
    CHECK (ink.right <= Sheet::Width - Sheet::Inch && ink.bottom <= Sheet::Height - Sheet::Inch) ;
  }

  text.What.PointSize = 18 ;                        // twice the size: twice the paper, or a little less
  const int             more = text.Print () ;
  CHECK (more >= 2 * pages - 1 && more <= 2 * pages + 1) ;
  CHECK_EQ (TextLines (), 150) ;

  // the size that was asked for, also when the window's is not a whole number of points
  text.Edit->SetFontSpec ("Courier New", 850, FW_NORMAL, false) ;
  text.Edit->Send (SCI_SETFONTQUALITY, SC_EFF_QUALITY_NON_ANTIALIASED) ;
  text.What.PointSize = 9 ;
  CHECK_EQ (text.Print (), pages) ;
  const Pixels          odd = Sheet::Pages [0] ;
  text.Edit->SetFontSpec ("Courier New", 1000, FW_NORMAL, false) ;
  CHECK_EQ (text.Print (), pages) ;
  CHECK (Sheet::Pages [0] == odd) ;

  Text                  empty ("") ;
  CHECK_EQ (empty.Print (), 0) ;
  CHECK_EQ (Sheet::Begun, 0) ;
}

// files that a converter has written can have a line of any length
TEST_GROUP (PrintLongLine)
{
  Text                  page (std::string (3000, 'x')) ;
  CHECK_EQ (page.Print (), 1) ;
  const int             rows = TextLines () ;       // of which the last may not be full

  Text                  text (std::string (30000, 'x') + "\r\n" + Lines (1, 2)) ;
  CHECK (text.Print () >= 4) ;
  CHECK (TextLines () - 2 >= 10 * (rows - 1)) ;
  CHECK (TextLines () - 2 <= 10 * rows) ;

  // the same from the middle of a row on: what is selected
  text.Edit->Send (SCI_SETSEL, 50, 29950) ;
  CHECK (text.Print (CODEMAX_PRINT_SELECTION) >= 4) ;
  CHECK (TextLines () >= 10 * (rows - 1) - 2) ;
  CHECK (TextLines () <= 10 * rows) ;
}

TEST_GROUP (PrintPageRange)
{
  Text                  text (Lines (1, 200)) ;
  const int             pages = text.Print (CODEMAX_PRINT_PAGENUMS) ;
  const std::vector<Pixels> all = Sheet::Pages ;

  CHECK (pages >= 3) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_PAGENUMS, 2, 3), 2) ;
  CHECK (Sheet::Pages.size () == 2 && Sheet::Pages [0] == all [1] && Sheet::Pages [1] == all [2]) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_PAGENUMS, pages, pages + 5), 1) ;
  CHECK (Sheet::Pages.size () == 1 && Sheet::Pages [0] == all [pages - 1]) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_PAGENUMS, pages + 1, pages + 5), 0) ;
  CHECK_EQ (Sheet::Begun, 0) ;
}

TEST_GROUP (PrintSelection)
{
  Text                  text (Lines (1, 150)) ;
  CodemaxRange          range = { { 9, 0 }, { 19, 0 }, FALSE } ;     // lines 10 to 19

  text.Edit->SetSel (&range) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_SELECTION), 1) ;
  CHECK_EQ (TextLines (), 10) ;
}

TEST_GROUP (PrintHeadAndFoot)
{
  Text                  text (Lines (1, 20)) ;
  const int             inch = GetDeviceCaps (Sheet ().DC, LOGPIXELSY) ;
  const int             head = inch + inch / 6 ;        // the first line within the margins, 12 points high
  const int             foot = Sheet::Height - inch - inch / 6 ;

  CHECK_EQ (text.Print (), 1) ;
  CHECK_EQ (TextLines (Sheet::Pages [0]), 20) ;
  const RECT            plain = Ink (Sheet::Pages [0]) ;

  CHECK_EQ (text.Print (CODEMAX_PRINT_FILENAME), 1) ;
  CHECK_EQ (TextLines (Sheet::Pages [0]), 21) ;
  CHECK_EQ (TextLines (Sheet::Pages [0], 0, head), 1) ;
  CHECK (Ink (Sheet::Pages [0]).left < Sheet::Inch + 8) ;

  CHECK_EQ (text.Print (CODEMAX_PRINT_DATETIME), 1) ;
  CHECK_EQ (TextLines (Sheet::Pages [0], 0, head), 1) ;
  RECT                  date = Ink (Sheet::Pages [0]) ;
  CHECK (date.right > plain.right && date.right <= Sheet::Width - inch + 1) ;
  text.Edit->LoadText (" ") ;                       // the date alone
  CHECK_EQ (text.Print (CODEMAX_PRINT_DATETIME), 1) ;
  date = Ink (Sheet::Pages [0]) ;
  CHECK (date.left > Sheet::Width / 2) ;
  text.Edit->LoadText (Lines (1, 20)) ;

  CHECK_EQ (text.Print (CODEMAX_PRINT_PAGENUMS), 1) ;
  CHECK_EQ (TextLines (Sheet::Pages [0]), 21) ;
  CHECK_EQ (TextLines (Sheet::Pages [0], foot), 1) ;

  // the same head on each page, and a name that is too long leaves room for the date
  text.Edit->LoadText (Lines (1, 150)) ;
  CHECK (text.Print (CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_DATETIME) >= 2) ;
  const size_t          rows = (size_t) head * Sheet::Width ;
  CHECK (std::equal (Sheet::Pages [0].begin (), Sheet::Pages [0].begin () + rows, Sheet::Pages [1].begin ())) ;
  const std::string     longname = std::string (200, 'M') + ".pov" ;
  text.Edit->LoadText (Lines (1, 20)) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_DATETIME), 1) ;
  const Pixels          dated = Sheet::Pages [0] ;
  text.What.FileName = longname.c_str () ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_DATETIME), 1) ;
  size_t                covered = 0 ;
  for (size_t i = 0 ; i < rows ; i++)
    covered += (int) (i % Sheet::Width) >= date.left && dated [i] != Sheet::Pages [0] [i] ;
  CHECK_EQ (covered, (size_t) 0) ;
  CHECK (Ink (Sheet::Pages [0]).left < Sheet::Inch + 8 && TextLines (Sheet::Pages [0]) == 21) ;

}

// the border is within the margins like everything else, with room on both sides of it
TEST_GROUP (PrintBorder)
{
  Text                  text (Lines (1, 150)) ;
  int                   thickness = 0 ;

  for (DWORD border : { CODEMAX_PRINT_BORDERTHIN, CODEMAX_PRINT_BORDERTHICK })
  {
    CHECK_CONTEXT ("border %lu", border) ;
    CHECK (text.Print (border) >= 2) ;
    for (const Pixels &page : Sheet::Pages)
    {
      const RECT        box = Ink (page) ;
      CHECK_EQ (box.left, (LONG) Sheet::Inch) ;
      CHECK_EQ (box.top, (LONG) Sheet::Inch) ;
      CHECK_EQ (box.right, (LONG) (Sheet::Width - Sheet::Inch)) ;
      CHECK_EQ (box.bottom, (LONG) (Sheet::Height - Sheet::Inch)) ;
      CHECK (page [(size_t) box.top * Sheet::Width + (box.left + box.right) / 2] == RGB (0, 0, 0)) ;

      // along the rows from the left: the line, room, and the text
      int               line = 0, room = Sheet::Width ;
      while (page [(size_t) (box.top + box.bottom) / 2 * Sheet::Width + box.left + line] != White)
        line++ ;
      for (int y = box.top + line ; y < box.bottom - line ; y++)
      {
        int             x = box.left + line ;
        while (x < box.right - line && page [(size_t) y * Sheet::Width + x] == White)
          x++ ;
        room = min (room, x - (int) box.left - line) ;
      }
      CHECK (line > thickness) ;                    // the thick one is thicker
      CHECK (room >= Sheet::Inch / 16 && room <= Sheet::Inch / 6) ;
      if (&page == &Sheet::Pages.back ())
        thickness = line ;
    }

    CHECK (text.Print (border | CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_DATETIME | CODEMAX_PRINT_PAGENUMS) >= 2) ;
    for (const Pixels &page : Sheet::Pages)
      CHECK_EQ (TextLines (page), 3) ;              // the head, the text in its border, the foot
  }
  CHECK_CONTEXT ("") ;
}

// a printer that is switched off in the middle
// the margins are chosen before the paper is

TEST_GROUP (PrintRoom)
{
  Text                  text (Lines (1, 150)) ;

  CHECK_CONTEXT ("5 inches at the top and at the bottom, on an upright sheet and on one that lies") ;
  SetRect (&text.What.Margin, 1000, 5000, 1000, 5000) ;
  CHECK (text.HasRoom ()) ;
  SetRect (&text.Paper.Sheet, 0, 0, Sheet::Height, Sheet::Width) ;
  text.Paper.Reach = text.Paper.Sheet ;
  CHECK (!text.HasRoom ()) ;
  CHECK_CONTEXT ("margins that meet at the sides") ;
  SetRect (&text.What.Margin, 6000, 1000, 6000, 1000) ;
  CHECK (!text.HasRoom ()) ;
  CHECK_CONTEXT ("the head and the foot take the rest") ;
  SetRect (&text.What.Margin, 1000, 3900, 1000, 3900) ;
  CHECK (text.HasRoom ()) ;
  CHECK (!text.HasRoom (CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_PAGENUMS)) ;
  CHECK_CONTEXT ("no text") ;
  Text                  empty ("") ;
  CHECK (empty.HasRoom ()) ;
}

TEST_GROUP (PrintReach)
{
  static const DWORD    flags [] = { 0, CODEMAX_PRINT_FILENAME | CODEMAX_PRINT_PAGENUMS | CODEMAX_PRINT_DATETIME, CODEMAX_PRINT_BORDERTHIN } ;
  Text                  text (Lines (1, 150)) ;

  SetRect (&text.What.Margin, 100, 100, 100, 100) ;
  InflateRect (&text.Paper.Reach, -Sheet::Inch / 2, -Sheet::Inch / 2) ;     // half an inch at each side that the printer leaves white
  for (DWORD flag : flags)
  {
    CHECK_CONTEXT ("flags %#x", flag) ;
    CHECK (text.Print (flag) >= 2) ;
    if (flag == 0)
      CHECK_EQ (TextLines (), 150) ;
    for (const Pixels &page : Sheet::Pages)
    {
      const RECT        ink = Ink (page) ;
      CHECK (ink.left >= text.Paper.Reach.left && ink.top >= text.Paper.Reach.top) ;
      CHECK (ink.right <= text.Paper.Reach.right && ink.bottom <= text.Paper.Reach.bottom) ;
    }
  }

  CHECK_CONTEXT ("no margins: as far as the printer reaches") ;
  SetRect (&text.What.Margin, 0, 0, 0, 0) ;
  CHECK (text.Print () >= 2) ;
  const RECT            ink = Ink (Sheet::Pages [0]) ;
  CHECK (ink.left >= text.Paper.Reach.left && ink.left < text.Paper.Reach.left + Sheet::Inch / 8) ;
  CHECK (ink.top >= text.Paper.Reach.top && ink.top < text.Paper.Reach.top + Sheet::Inch / 8) ;
}

TEST_GROUP (PrintRefused)
{
  Text                  text (Lines (1, 150)) ;

  CHECK_EQ (text.Print (0, 0, 0, 1), -1) ;
  CHECK_EQ (GetLastError (), (DWORD) ERROR_NOT_READY) ;          // the printer's own reason
  CHECK_EQ ((int) Sheet::Pages.size (), 0) ;
  CHECK_EQ (text.Print (0, 0, 0, 2), -1) ;
  CHECK_EQ ((int) Sheet::Pages.size (), 1) ;
}

// The paper is white, whatever the window looks like. (Yellow and white letters cannot be read on it.)
TEST_GROUP (PrintColors)
{
  Text                  text (Scene, tlPOVRay) ;
  CodemaxColors         after ;

  text.Edit->SetColors (&DefaultColours) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_COLOR), 1) ;
  const std::set<COLORREF> light = Colors (Sheet::Pages [0]) ;
  CHECK (light.count (DefaultColours.CommentForeground) != 0) ;      // the colors of the window
  CHECK (light.count (DefaultColours.StringForeground) != 0) ;
  CHECK (light.count (DefaultColours.NumberForeground) != 0) ;
  CHECK_EQ (text.Print (), 1) ;
  CHECK (Colors (Sheet::Pages [0]) == std::set<COLORREF> ({ RGB (0, 0, 0) })) ;

  text.Edit->SetColors (&CJCColours) ;
  CHECK_EQ (text.Print (), 1) ;
  CHECK (Colors (Sheet::Pages [0]) == std::set<COLORREF> ({ RGB (0, 0, 0) })) ;
  const Pixels          black = Sheet::Pages [0] ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_COLOR), 1) ;
  const std::set<COLORREF> dark = Colors (Sheet::Pages [0]) ;
  CHECK (dark.size () >= 4) ;                       // text, comment and string, number, operator
  for (COLORREF c : dark)
  {
    CHECK_CONTEXT ("a letter with the color %d, %d, %d", GetRValue (c), GetGValue (c), GetBValue (c)) ;
    CHECK (MessageContrast (c, White) >= 4.5) ;
  }
  CHECK_CONTEXT ("") ;
  CHECK_EQ (TextLines (Sheet::Pages [0]), 3) ;
  size_t                missing = 0 ;
  for (size_t i = 0 ; i < black.size () ; i++)
    missing += (black [i] == White) != (Sheet::Pages [0] [i] == White) ;
  CHECK_EQ (missing, (size_t) 0) ;                  // each letter that is there in black is there in color

  text.Edit->GetColors (&after) ;
  CHECK (memcmp (&after, &CJCColours, sizeof (after)) == 0) ;
}

// "Use fancy text": bold, italic and underlined as in the window
TEST_GROUP (PrintFontStyles)
{
  Text                  text (Scene, tlPOVRay) ;
  CodemaxFontStyles     styles ;

  memset (&styles, CODEMAX_FONT_NORMAL, sizeof (styles)) ;
  text.Edit->SetFontStyles (&styles) ;
  CHECK_EQ (text.Print (), 1) ;
  const Pixels          plain = Sheet::Pages [0] ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_RICHFONTS), 1) ;
  CHECK (Sheet::Pages [0] == plain) ;

  styles.Comment = CODEMAX_FONT_BOLD ;
  styles.String = CODEMAX_FONT_UNDERLINE ;
  styles.Number = CODEMAX_FONT_ITALIC ;
  text.Edit->SetFontStyles (&styles) ;
  CHECK_EQ (text.Print (), 1) ;
  CHECK (Sheet::Pages [0] == plain) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_RICHFONTS), 1) ;
  CHECK (Sheet::Pages [0] != plain) ;
}

// what the window shows besides the text is not printed
TEST_GROUP (PrintWithoutMarks)
{
  Text                  text (Scene, tlPOVRay) ;
  EditDisplay           display = EditDisplay () ;

  text.Edit->SetColors (&DefaultColours) ;
  CHECK_EQ (text.Print (CODEMAX_PRINT_COLOR), 1) ;
  const Pixels          plain = Sheet::Pages [0] ;
  auto same = [&] (void) { return (text.Print (CODEMAX_PRINT_COLOR) == 1 && Sheet::Pages [0] == plain) ; } ;

  display.BraceHighlight = display.ShowErrorText = display.HighlightCurrentLine = display.IndentGuides = display.FoldMargin = true ;
  text.Edit->SetDisplay (display) ;
  CHECK (same ()) ;
  text.Edit->Send (SCI_BRACEHIGHLIGHT, 20, 70) ;
  CHECK (same ()) ;
  text.Edit->Send (SCI_MARKERADD, 0, 1) ;           // a bookmark
  CHECK (same ()) ;
  text.Edit->SetErrorLine (2, "Parse Error: this is not a sphere") ;
  CHECK (text.Edit->Send (SCI_EOLANNOTATIONGETVISIBLE) != EOLANNOTATION_HIDDEN) ;
  CHECK (same ()) ;
  for (int indicator : { 8, 9 })                    // the other places of a word, and Mark All
  {
    text.Edit->Send (SCI_INDICSETSTYLE, indicator, INDIC_ROUNDBOX) ;
    text.Edit->Send (SCI_SETINDICATORCURRENT, indicator) ;
    text.Edit->Send (SCI_INDICATORFILLRANGE, 13, 6) ;
    CHECK (same ()) ;
  }
  text.Edit->EnableWhitespaceDisplay (true) ;
  CHECK (same ()) ;
  text.Edit->Send (SCI_SETVIEWEOL, 1) ;
  CHECK (same ()) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The settings for printing: the margins that a page gets (MarginsOfPage) and what the page Printing of the Preferences says
// of them, and the size of the letters in the windows Print and Page Setup.

namespace
{

// the settings are put back afterwards
class PrintSettings
{
public:
  PrintSettings () :
    m_Numbers { PrintPointSize, PrintUseBorder, PrintTopMargin, PrintLeftMargin, PrintBottomMargin, PrintRightMargin },
    m_Ticks { PrintUseColor, PrintUseFancyText, PrintUsePageNumbers, PrintUseDateTime, PrintUseFileName, PrintMarginUnitsMetric }
  {
  }

  ~PrintSettings ()
  {
    PrintPointSize = m_Numbers [0] ;
    PrintUseBorder = m_Numbers [1] ;
    PrintTopMargin = m_Numbers [2] ;
    PrintLeftMargin = m_Numbers [3] ;
    PrintBottomMargin = m_Numbers [4] ;
    PrintRightMargin = m_Numbers [5] ;
    PrintUseColor = m_Ticks [0] ;
    PrintUseFancyText = m_Ticks [1] ;
    PrintUsePageNumbers = m_Ticks [2] ;
    PrintUseDateTime = m_Ticks [3] ;
    PrintUseFileName = m_Ticks [4] ;
    PrintMarginUnitsMetric = m_Ticks [5] ;
  }

private:
  int           m_Numbers [6] ;
  bool          m_Ticks [6] ;
} ;

void SetMargins (int Left, int Top, int Right, int Bottom, bool Metric)
{
  PrintLeftMargin = Left ;
  PrintTopMargin = Top ;
  PrintRightMargin = Right ;
  PrintBottomMargin = Bottom ;
  PrintMarginUnitsMetric = Metric ;
}

// what a page gets, asked for in millimeters (Metric) or in inches
std::string Margins (bool Metric)
{
  char       str [128] ;
  const RECT r = MarginsOfPage (Metric) ;

  sprintf (str, "%d %d %d %d %s", (int) r.left, (int) r.top, (int) r.right, (int) r.bottom, Metric ? "mm/100" : "inch/1000") ;
  return (str) ;
}

}

TEST_GROUP (PrintMargins)
{
  PrintSettings settings ;

  CHECK_CONTEXT ("Page Setup was never used") ;
  SetMargins (-1, -1, -1, -1, false) ;
  CHECK_EQ (Margins (false), std::string ("750 750 750 750 inch/1000")) ;
  CHECK_EQ (Margins (true), std::string ("1905 1905 1905 1905 mm/100")) ;
  CHECK_EQ (MetricToInchThousandths (1905), 750) ;
  CHECK_EQ (OptionsMarginsText (), std::string ("Margins: 0.75 inch (19 mm) on each side")) ;

  CHECK_CONTEXT ("one is missing, in a file that was changed by hand") ;
  SetMargins (500, 500, -1, 500, false) ;
  CHECK_EQ (Margins (false), std::string ("750 750 750 750 inch/1000")) ;
  CHECK_EQ (OptionsMarginsText (), std::string ("Margins: 0.75 inch (19 mm) on each side")) ;

  CHECK_CONTEXT ("chosen in inches") ;
  SetMargins (500, 600, 1250, 0, false) ;
  CHECK_EQ (Margins (false), std::string ("500 600 1250 0 inch/1000")) ;
  CHECK_EQ (Margins (true), std::string ("500 600 1250 0 inch/1000")) ;
  CHECK_EQ (OptionsMarginsText (), std::string ("Margins: left 0.50, top 0.60, right 1.25, bottom 0.00 inches")) ;

  CHECK_CONTEXT ("chosen in millimeters") ;
  SetMargins (1000, 1250, 0, 2000, true) ;
  CHECK_EQ (Margins (false), std::string ("1000 1250 0 2000 mm/100")) ;
  CHECK_EQ (Margins (true), std::string ("1000 1250 0 2000 mm/100")) ;
  CHECK_EQ (OptionsMarginsText (), std::string ("Margins: left 10.0, top 12.5, right 0.0, bottom 20.0 mm")) ;
}

// The Preferences take 0 to 72 points, and 0 means the size that the text has in the editor. The windows Print and Page
// Setup show the same setting and store what they show, so they must not make another number of it. (Here a window that is
// never shown stands for them. It has the controls that the two hooks ask for.)
TEST_GROUP (PrintPointSizes)
{
  PrintSettings settings ;
  const HWND    window = CreateWindowEx (0, "STATIC", "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL) ;
  auto control = [window] (const char *Class, DWORD Style, int Id)
  {
    return (CreateWindowEx (0, Class, "", WS_CHILD | Style, 0, 0, 10, 10, window, (HMENU) (INT_PTR) Id, NULL, NULL)) ;
  } ;

  InitCommonControls () ;
  const HWND number = control ("EDIT", ES_NUMBER, IDC_POINTSIZE) ;
  const HWND spin = control (UPDOWN_CLASS, UDS_SETBUDDYINT | UDS_NOTHOUSANDS, IDC_SPIN) ;
  if (!CHECK (window != NULL && number != NULL && spin != NULL))
    return ;
  SendMessage (spin, UDM_SETBUDDY, (WPARAM) number, 0) ;
  for (int id : { IDC_USECOLOR, IDC_USEFANCYTEXT, IDC_PAGENUMBERS, IDC_DATETIME, IDC_FILENAME })
    control ("BUTTON", BS_AUTOCHECKBOX, id) ;
  for (int id : { IDC_BORDERNONE, IDC_BORDERTHIN, IDC_BORDERTHICK })
    control ("BUTTON", BS_CHECKBOX, id) ;

  for (bool page : { false, true })
    for (int size : { 9, 72, 4, 1, 0 })
    {
      const auto hook = page ? PageSetupHook : PrintHook ;

      CHECK_CONTEXT ("%s, %d points", page ? "Page Setup" : "Print", size) ;
      PrintPointSize = size ;
      hook (window, WM_INITDIALOG, 0, 0) ;
      CHECK_EQ ((int) GetDlgItemInt (window, IDC_POINTSIZE, NULL, FALSE), size) ;
      CHECK_EQ ((int) hook (window, WM_COMMAND, IDOK, 0), 0) ;
      CHECK_EQ (PrintPointSize, size) ;
    }
  DestroyWindow (window) ;
}
