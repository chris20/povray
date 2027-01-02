//******************************************************************************
///
/// @file windows/pvprefslayout.cpp
///
/// Where everything stands on a page of the Preferences: worked out from the
/// table of settings, in dialog units.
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

#include <algorithm>

namespace povwin
{

namespace
{

// all in dialog units
const int               GroupGap = 10 ;             // above the title of the next group
const int               RowGap = 4 ;                // below a title, and between two rows that belong together
const int               NoteGap = 2 ;               // between a control and its sentence
const int               LineHeight = 8 ;
const int               CheckHeight = 10 ;
const int               FieldHeight = 13 ;          // of a field and of a list that drops down (whose font decides)
const int               FieldTextTop = 2 ;          // from the top of a field to the label beside it
const int               ButtonHeight = 14 ;
const int               ButtonTextTop = 3 ;
const int               ButtonLeast = 50 ;          // the least width of a button
const int               ButtonMargins = 14 ;        // at both sides of its text
const int               BoxWidth = 12 ;             // from the left edge of a tick box or a radio button to its text
const int               LabelGap = 4 ;              // between a label and its field
const int               BesideGap = 10 ;            // between two controls of a row
const int               ButtonGap = 4 ;             // between two buttons, or a field and its button
const int               ArrowsWidth = 10 ;
const int               ComboExtra = 22 ;           // the button of a list that drops down, and the space around the text
const int               ComboLeast = 40 ;
const int               ComboUnknown = 160 ;        // a list whose choices are not known
const int               SliderWidth = 120 ;
const int               PercentWidth = 24 ;
const int               PathLeast = 60 ;
const int               PlaceWidth = 14 ;           // one of the nine buttons: a square on the screen, or nearly
const int               PlaceHeight = 13 ;
const int               PlaceGap = 1 ;

class PageLayout
{
public:
  PageLayout (int Width, const PrefScreen& Screen, std::vector<PrefPiece>& Pieces) :
    m_Width (Width), m_Screen (Screen), m_Pieces (Pieces), m_Texts (0), m_Left (0), m_Top (0), m_Right (0), m_Bottom (0), m_FieldX (0), m_ComboWidth (0)
  {
  }

  int Page (int page)
  {
    std::vector<int> group ;

    m_Pieces.clear () ;
    for (int row = PrefFirstRow (page) ; row < PrefFirstRow (page + 1) ; row++)
    {
      if (PrefRows [row].Kind == pkInner || (m_Screen.Shown && !m_Screen.Shown (PrefRows [row])))
        continue ;
      if (PrefRows [row].Kind == pkGroup)
      {
        Group (group) ;
        group.clear () ;
      }
      group.push_back (row) ;
    }
    Group (group) ;
    return (m_Bottom) ;
  }

private:
  int TextWidth (const std::string& text, bool bold = false) const
  {
    int across, down ;
    m_Screen.Measure (text, bold, 0, &across, &down) ;
    return (across + 1) ;                           // (what is rounded when it becomes pixels)
  }

  void Add (PrefPieceKind kind, int row, int id, int choice, const std::string& text, int x, int y, int width, int height)
  {
    PrefPiece piece = { kind, row, id, choice, text, x, y, width, height } ;
    m_Pieces.push_back (piece) ;
    m_Right = std::max (m_Right, x + width) ;
    m_Bottom = std::max (m_Bottom, y + height) ;
  }

  // a text that goes on in the next line at the right end of the page
  void Lines (PrefPieceKind kind, int row, const std::string& text, int x, int y)
  {
    int across, down ;
    m_Screen.Measure (text, kind == peTitle, m_Width - x, &across, &down) ;
    Add (kind, row, PrefTextFirst + m_Texts++, 0, text, x, y, m_Width - x, down) ;
  }

  // The place for something so wide: behind what the row has, if it is to stand beside that and fits there, else in a new row.
  void Place (const PrefRow& row, int width, int gap)
  {
    if ((row.Flags & prBeside) != 0 && m_Right + gap + width <= m_Width)
      m_Left = m_Right + gap ;
    else
    {
      m_Top = m_Bottom + RowGap ;
      m_Left = PrefIndent + ((row.Flags & prUnder) != 0 ? BoxWidth : 0) ;
      m_Right = m_Left ;
    }
  }

  static bool HasLabel (const PrefRow& row)
  {
    return (row.Kind == pkNumber || row.Kind == pkCombo || row.Kind == pkSlider || row.Kind == pkPlaces || (row.Kind == pkText && *row.Label != '\0')) ;
  }

  static std::string LabelText (const PrefRow& row)
  {
    return (std::string (row.Label) + ":") ;
  }

  std::vector<std::string> Choices (const PrefRow& row) const
  {
    std::vector<std::string> choices ;
    if (m_Screen.Choices)
      choices = m_Screen.Choices (row) ;
    return (choices.empty () ? PrefSplit (row.Choices) : choices) ;
  }

  int ButtonWidth (const PrefRow& row) const
  {
    return (std::max (ButtonLeast, TextWidth (row.Label) + ButtonMargins)) ;
  }

  int FieldWidth (const PrefRow& row) const
  {
    switch (row.Kind)
    {
      case pkNumber :
           return (std::max (TextWidth (std::to_string (row.Low)), TextWidth (std::to_string (row.High))) + 10 + ArrowsWidth) ;

      case pkCombo :
      {
           int width = 0 ;
           for (const std::string& choice : Choices (row))
             width = std::max (width, TextWidth (choice)) ;
           return (width == 0 ? ComboUnknown : std::max (ComboLeast, width + ComboExtra)) ;
      }

      case pkSlider :
           return (SliderWidth + LabelGap + PercentWidth) ;

      case pkPlaces :
           return (3 * PlaceWidth + 2 * PlaceGap) ;

      default :
           return (PathLeast) ;
    }
  }

  // how much of a row the buttons take that stand behind the control in it
  int ButtonsBehind (const std::vector<int>& rows, size_t i) const
  {
    int width = 0 ;
    for (i++ ; i < rows.size () && PrefRows [rows [i]].Kind == pkButton && (PrefRows [rows [i]].Flags & prBeside) != 0 ; i++)
      width += ButtonGap + ButtonWidth (PrefRows [rows [i]]) ;
    return (width) ;
  }

  void Group (const std::vector<int>& rows)
  {
    if (rows.empty ())
      return ;

    // the fields of a group stand below each other, behind the longest label, and its lists have the width of the widest
    int labels = 0 ;
    int fields = 0 ;
    m_ComboWidth = 0 ;
    for (int i : rows)
      if (HasLabel (PrefRows [i]) && (PrefRows [i].Flags & prBeside) == 0)
      {
        int indent = (PrefRows [i].Flags & prUnder) != 0 ? BoxWidth : 0 ;
        labels = std::max (labels, indent + TextWidth (LabelText (PrefRows [i]))) ;
        fields = std::max (fields, FieldWidth (PrefRows [i])) ;
        if (PrefRows [i].Kind == pkCombo)
          m_ComboWidth = std::max (m_ComboWidth, FieldWidth (PrefRows [i])) ;
      }
    m_FieldX = std::max (PrefIndent + 20, std::min (PrefIndent + labels + LabelGap, m_Width - fields)) ;

    for (size_t i = 0 ; i < rows.size () ; i++)
    {
      const PrefRow& row = PrefRows [rows [i]] ;
      Row (rows, i, row) ;
      if (row.Note != NULL)
      {
        bool box = row.Kind == pkCheck || row.Kind == pkRadio ;
        Lines (peSentence, rows [i], row.Note, PrefIndent + (box ? BoxWidth : 0), m_Bottom + NoteGap) ;
      }
    }
  }

  void Row (const std::vector<int>& rows, size_t i, const PrefRow& row)
  {
    int number = rows [i] ;
    int width ;

    switch (row.Kind)
    {
      case pkGroup :
           Lines (peTitle, number, row.Label, 0, m_Bottom + (m_Pieces.empty () ? 0 : GroupGap)) ;
           break ;

      case pkNote :
           Lines (peSentence, number, row.Label, PrefIndent, m_Bottom + RowGap) ;
           break ;

      case pkCheck :
           Box (peCheck, number, row, row.Id, 0, row.Label) ;
           break ;

      case pkRadio :
      {
           std::vector<std::string> choices = Choices (row) ;
           for (size_t c = 0 ; c < choices.size () ; c++)
             Box (peRadio, number, row, row.Id + (int) c, (int) c, choices [c]) ;
           break ;
      }

      case pkNumber :
      case pkCombo :
      case pkSlider :
      case pkPlaces :
           width = Label (number, row, row.Kind == pkCombo && (row.Flags & prBeside) == 0 ? m_ComboWidth : FieldWidth (row)) ;
           if (row.Kind == pkNumber)
           {
             Add (peEdit, number, row.Id, 0, "", m_Left, m_Top, width, FieldHeight) ;
             Add (peArrows, number, row.Id + PrefExtraOffset, 0, "", m_Left + width - ArrowsWidth, m_Top, ArrowsWidth, FieldHeight) ;
           }
           else if (row.Kind == pkCombo)
             Add (peCombo, number, row.Id, 0, "", m_Left, m_Top, width, FieldHeight) ;
           else if (row.Kind == pkSlider)
           {
             Add (peSlider, number, row.Id, 0, "", m_Left, m_Top, SliderWidth, FieldHeight) ;
             Add (pePercent, number, row.Id + PrefExtraOffset, 0, "", m_Left + SliderWidth + LabelGap, m_Top + FieldTextTop, PercentWidth, LineHeight) ;
           }
           else
             for (int p = 0 ; p < PrefControls (row) ; p++)
               Add (pePlace, number, row.Id + p, p, "", m_Left + (p % 3) * (PlaceWidth + PlaceGap), m_Top + (p / 3) * (PlaceHeight + PlaceGap),
                    PlaceWidth, PlaceHeight) ;
           break ;

      case pkText :
           width = ButtonsBehind (rows, i) ;
           if (*row.Label != '\0')
             Label (number, row, PathLeast) ;
           else
             Place (row, PathLeast, BesideGap) ;
           if ((row.Flags & prField) != 0)
             Add (pePath, number, row.Id, 0, "", m_Left, m_Top, m_Width - width - m_Left, FieldHeight) ;
           else
             Add (peText, number, row.Id, 0, "", m_Left, m_Top + ButtonTextTop, m_Width - width - m_Left, LineHeight) ;
           break ;

      case pkButton :
           width = ButtonWidth (row) ;
           Place (row, width, ButtonGap) ;
           Add (peButton, number, row.Id, 0, row.Label, m_Left, m_Top, width, ButtonHeight) ;
           break ;

      case pkPart :
      {
           int height = 0 ;
           width = 0 ;
           m_Screen.PartSize (PrefPartDialog (row.Id), &width, &height) ;
           Place (row, width, BesideGap) ;
           Add (pePart, number, row.Id, 0, "", m_Left, m_Top, width, height) ;
           break ;
      }

      case pkInner :
           break ;
    }
  }

  // a tick box or a radio button; its text may need more than one line
  void Box (PrefPieceKind kind, int number, const PrefRow& row, int id, int choice, const std::string& text)
  {
    int width = BoxWidth + TextWidth (text) + 1 ;
    int across, down ;

    Place (row, width, BesideGap) ;
    if (m_Left + width <= m_Width)
      Add (kind, number, id, choice, text, m_Left, m_Top, width, CheckHeight) ;
    else
    {
      m_Screen.Measure (text, false, m_Width - m_Left - BoxWidth - 1, &across, &down) ;
      Add (kind, number, id, choice, text, m_Left, m_Top, m_Width - m_Left, down + CheckHeight - LineHeight) ;
    }
  }

  // The label of a field, and the place of the field behind it. Returns the width of the field, which is less than wanted
  // where the page ends before.
  int Label (int number, const PrefRow& row, int field)
  {
    std::string text = LabelText (row) ;
    int width = TextWidth (text) ;

    Place (row, width + LabelGap + field, BesideGap) ;
    Add (peLabel, number, row.Id + PrefLabelOffset, 0, text, m_Left, m_Top + FieldTextTop, width, LineHeight) ;
    m_Left = m_Left > m_FieldX ? m_Left + width + LabelGap : m_FieldX ;
    return (std::min (field, m_Width - m_Left)) ;
  }

  int                     m_Width ;
  const PrefScreen&       m_Screen ;
  std::vector<PrefPiece>& m_Pieces ;
  int                     m_Texts ;                 // how many titles and sentences there are
  int                     m_Left ;                  // where the next piece stands ...
  int                     m_Top ;
  int                     m_Right ;                 // ... where the last one of its row ends ...
  int                     m_Bottom ;                // ... and where the lowest one does
  int                     m_FieldX ;                // where the fields of the group stand
  int                     m_ComboWidth ;            // of the lists of the group that drop down
} ;

}

int PrefLayOut (int Page, int Width, const PrefScreen& Screen, std::vector<PrefPiece>& Pieces)
{
  return (PageLayout (Width, Screen, Pieces).Page (Page)) ;
}

// ---- texts in a font ---------------------------------------------------------------------------------------------------

PrefFonts::PrefFonts (HFONT Normal, HFONT Bold) :
  m_Dc (CreateCompatibleDC (NULL)), m_Normal (Normal), m_Bold (Bold), m_BaseX (6), m_BaseY (13)
{
  static const char     letters [] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz" ;
  TEXTMETRIC            metrics ;
  SIZE                  size ;
  HGDIOBJ               before = SelectObject (m_Dc, Normal) ;

  // the dialog manager's own arithmetic
  if (GetTextMetrics (m_Dc, &metrics) && GetTextExtentPoint32 (m_Dc, letters, 52, &size))
  {
    m_BaseX = (size.cx / 26 + 1) / 2 ;
    m_BaseY = metrics.tmHeight ;
  }
  SelectObject (m_Dc, before) ;
}

PrefFonts::~PrefFonts ()
{
  DeleteDC (m_Dc) ;
}

void PrefFonts::Measure (const std::string& Text, bool Bold, int Width, int *Across, int *Down) const
{
  RECT                  r = { 0, 0, Width > 0 ? AcrossToPixels (Width) : 0x7fff, 0 } ;
  HGDIOBJ               before = SelectObject (m_Dc, Bold ? m_Bold : m_Normal) ;

  DrawText (m_Dc, Text.c_str (), (int) Text.size (), &r, DT_CALCRECT | DT_LEFT | (Width > 0 ? DT_WORDBREAK : DT_SINGLELINE)) ;
  SelectObject (m_Dc, before) ;
  *Across = (r.right * 4 + m_BaseX - 1) / m_BaseX ;
  *Down = (r.bottom * 8 + m_BaseY - 1) / m_BaseY ;
}

}
