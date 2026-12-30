//******************************************************************************
///
/// @file windows/cmedit/display.cpp
///
/// The editor's display features on Scintilla: brace highlight, the parse
/// error's text beside its line, line numbers, zoom, folding, the current
/// line, indentation guides, word wrap, occurrences of the selected word,
/// change history, line endings, the regular expression syntax and the
/// drawing technology; the [Display] section of pvedit.ini and the
/// Editor > Display menu.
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

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "..\pvedit.h"
#include "..\pvdpi.h"
#include "..\pvunderlaygui.h"
#include "cscintilla_res.h"

#include <string>
#include <vector>
#include <algorithm>

extern CCodeMax         *Editor ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern int              EditorCount ;
extern EditConfigStruct EditConfig ;

//------------------------------------------------------------------------------------------------------------------------
// colours: every colour here is derived from the 31 of the scheme (CodemaxColors), none is a new setting

static COLORREF PickColour (COLORREF c, COLORREF dflt)
{
  return (c == CLR_INVALID ? dflt : c) ;
}

// a + (b - a) * Percent / 100, per channel
static COLORREF Blend (COLORREF a, COLORREF b, int Percent)
{
  int r = GetRValue (a) + (GetRValue (b) - GetRValue (a)) * Percent / 100 ;
  int g = GetGValue (a) + (GetGValue (b) - GetGValue (a)) * Percent / 100 ;
  int bl = GetBValue (a) + (GetBValue (b) - GetBValue (a)) * Percent / 100 ;
  return (RGB (r, g, bl)) ;
}

static bool IsDark (COLORREF c)
{
  return ((GetRValue (c) * 299 + GetGValue (c) * 587 + GetBValue (c) * 114) / 1000 < 128) ;
}

// SCI_SETELEMENTCOLOUR takes 0xAABBGGRR
static sptr_t WithAlpha (COLORREF c, int Alpha)
{
  return ((sptr_t) (c & 0xffffff) | ((sptr_t) (Alpha & 0xff) << 24)) ;
}

//------------------------------------------------------------------------------------------------------------------------
// set-up

void CScintilla::InitDisplay (void)
{
  static const int folders [7] [2] =
  {
    { SC_MARKNUM_FOLDEROPEN,    SC_MARK_BOXMINUS },
    { SC_MARKNUM_FOLDER,        SC_MARK_BOXPLUS },
    { SC_MARKNUM_FOLDERSUB,     SC_MARK_VLINE },
    { SC_MARKNUM_FOLDERTAIL,    SC_MARK_LCORNER },
    { SC_MARKNUM_FOLDEREND,     SC_MARK_BOXPLUSCONNECTED },
    { SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED },
    { SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER },
  } ;

  // margin 1 also carries the change-history markers; keeping them in a margin's mask stops them being drawn
  // in the text when the margin is hidden
  Call (SCI_SETMARGINMASKN, MarginSymbols, (1 << MarkerBookmark) | SC_MASK_HISTORY) ;
  // margin 2: folding; width 0 until FoldMargin is on. SC_AUTOMATICFOLD_CLICK handles the clicks itself
  Call (SCI_SETMARGINTYPEN, MarginFold, SC_MARGIN_SYMBOL) ;
  Call (SCI_SETMARGINMASKN, MarginFold, SC_MASK_FOLDERS) ;
  Call (SCI_SETMARGINWIDTHN, MarginFold, 0) ;
  Call (SCI_SETMARGINSENSITIVEN, MarginFold, 1) ;
  for (int i = 0 ; i < 7 ; i++)
    Call (SCI_MARKERDEFINE, folders [i] [0], folders [i] [1]) ;
  Call (SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE) ;
  // occurrences of the selected word: a translucent box under the text
  Call (SCI_INDICSETSTYLE, IndicatorOccurrence, INDIC_ROUNDBOX) ;
  Call (SCI_INDICSETUNDER, IndicatorOccurrence, 1) ;
  Call (SCI_INDICSETALPHA, IndicatorOccurrence, 60) ;
  Call (SCI_INDICSETOUTLINEALPHA, IndicatorOccurrence, 150) ;
  // the error text gets a style of its own above every lexer's styles, reached through the style offset; it is
  // touched once here so that it exists when SCI_STYLECLEARALL copies STYLE_DEFAULT (face and size) into it
  m_ErrorTextStyle = (int) Call (SCI_ALLOCATEEXTENDEDSTYLES, 1) ;
  Call (SCI_EOLANNOTATIONSETSTYLEOFFSET, m_ErrorTextStyle) ;
  Call (SCI_STYLESETITALIC, m_ErrorTextStyle, 1) ;
  Call (SCI_SETWRAPVISUALFLAGS, SC_WRAPVISUALFLAG_END) ;   // the wrap mark, used when wrapping is on
  Call (SCI_SETWRAPINDENTMODE, SC_WRAPINDENT_INDENT) ;
  // The horizontal scroll bar's range is the widest line painted so far (Scintilla assumes 2,000 pixels unless told):
  // it grows as wider lines come into view and is reset when what it has seen no longer counts (ResetScrollWidth)
  Call (SCI_SETSCROLLWIDTHTRACKING, 1) ;
  ResetScrollWidth () ;
}

// the widest line seen starts again from the lines in view: after a file is loaded, a change of font or zoom, and when
// wrapping goes off (Scintilla only ever widens it, so a line deleted or a smaller font would leave the bar too wide)
void CScintilla::ResetScrollWidth (void)
{
  Call (SCI_SETSCROLLWIDTH, 1) ;
}

// called by ApplyStyles after SCI_STYLECLEARALL
void CScintilla::ApplyDisplayStyles (void)
{
  const CodemaxColors &c = m_Colours ;
  COLORREF            back = PickColour (c.WindowBackground, GetSysColor (COLOR_WINDOW)) ;
  COLORREF            text = PickColour (c.TextForeground, GetSysColor (COLOR_WINDOWTEXT)) ;
  bool                dark = IsDark (back) ;

  // brace highlight: the matched pair keeps its earlier colour (scope keyword, bold) on a light tint of it; an
  // unmatched brace is red
  COLORREF scope = PickColour (c.ScopeKeywordForeground, text) ;
  Call (SCI_STYLESETBACK, STYLE_BRACELIGHT, Blend (back, scope, 20)) ;
  Call (SCI_STYLESETFORE, STYLE_BRACEBAD, dark ? RGB (255, 96, 96) : RGB (255, 0, 0)) ;
  Call (SCI_STYLESETBACK, STYLE_BRACEBAD, Blend (back, RGB (255, 0, 0), dark ? 35 : 20)) ;
  Call (SCI_STYLESETBOLD, STYLE_BRACEBAD, 1) ;
  // the error text in the error line's colour, so it reads as part of the marker
  Call (SCI_STYLESETFORE, m_ErrorTextStyle, text) ;
  Call (SCI_STYLESETBACK, m_ErrorTextStyle, PickColour (c.HighlightedLine, RGB (255, 255, 0))) ;
  Call (SCI_STYLESETITALIC, m_ErrorTextStyle, 1) ;
  // fold margin and markers
  COLORREF margin = Blend (back, text, 6) ;
  Call (SCI_SETFOLDMARGINCOLOUR, 1, margin) ;
  Call (SCI_SETFOLDMARGINHICOLOUR, 1, margin) ;
  for (int m = SC_MARKNUM_FOLDEREND ; m <= SC_MARKNUM_FOLDEROPEN ; m++)
  {
    Call (SCI_MARKERSETFORE, m, back) ;
    Call (SCI_MARKERSETBACK, m, Blend (back, text, 55)) ;
  }
  // C5: translucent, under the text: an opaque band would hide the error line's marker (the caret is on that line
  // after a parse error)
  if (m_Display.HighlightCurrentLine)
  {
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, WithAlpha (text, dark ? 0x30 : 0x18)) ;
    Call (SCI_SETCARETLINELAYER, SC_LAYER_UNDER_TEXT) ;
  }
  else
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) ;
  // the render under the text, when it is shown, is limited by the contrast of these two
  povwin::UnderlayPaneStyled (m_hWnd, text, back) ;
  // indentation guides: SCI_STYLECLEARALL made the guides the text colour
  Call (SCI_STYLESETFORE, STYLE_INDENTGUIDE, Blend (back, text, 40)) ;
  Call (SCI_STYLESETBACK, STYLE_INDENTGUIDE, back) ;
  // occurrences of the selected word
  Call (SCI_INDICSETFORE, IndicatorOccurrence, PickColour (c.KeywordForeground, text)) ;
  // on a dark background Scintilla's own light-grey selection and white-space dots do not fit; derive them.
  // On a light background Scintilla's defaults stay, so the beta-2 look is unchanged
  static const int elements [] =
  {
    SC_ELEMENT_SELECTION_BACK, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, SC_ELEMENT_SELECTION_SECONDARY_BACK,
    SC_ELEMENT_SELECTION_INACTIVE_BACK, SC_ELEMENT_WHITE_SPACE, SC_ELEMENT_FOLD_LINE
  } ;
  if (dark)
  {
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, WithAlpha (Blend (back, text, 35), 0xff)) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, WithAlpha (Blend (back, text, 28), 0xff)) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK, WithAlpha (Blend (back, text, 28), 0xff)) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, WithAlpha (Blend (back, text, 22), 0xff)) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_WHITE_SPACE, WithAlpha (Blend (back, text, 45), 0xff)) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_FOLD_LINE, WithAlpha (Blend (back, text, 45), 0xff)) ;
  }
  else
    for (size_t i = 0 ; i < sizeof (elements) / sizeof (elements [0]) ; i++)
      Call (SCI_RESETELEMENTCOLOUR, elements [i]) ;
}

// After every SCI_SETILEXER (a new lexer instance has no properties). LexPOV folds { } blocks, /* */ comments and
// the //{ //} comment pairs; "fold.directive" is read but does nothing in Lexilla 5.5.5, so #if ... #end is not folded
void CScintilla::ApplyFoldProperties (void)
{
  Call (SCI_SETPROPERTY, (uptr_t) "fold", (sptr_t) (m_Display.FoldMargin ? "1" : "0")) ;
  Call (SCI_SETPROPERTY, (uptr_t) "fold.comment", (sptr_t) "1") ;
  Call (SCI_SETPROPERTY, (uptr_t) "fold.compact", (sptr_t) "0") ;
}

// Scintilla starts the change history only while nothing can be undone (CellBuffer::ChangeHistorySet): after a load
// (OpenFile calls this), for a new file, or when every change has been undone. SCI_GETCHANGEHISTORY returns the
// option as set, not whether the history really started; a later load starts it
void CScintilla::ApplyChangeHistory (void)
{
  Call (SCI_SETCHANGEHISTORY, m_Display.ChangeHistory ? SC_CHANGE_HISTORY_ENABLED | SC_CHANGE_HISTORY_MARKERS : SC_CHANGE_HISTORY_DISABLED) ;
}

void CScintilla::SetDisplay (const EditDisplay &d)
{
  bool foldWas = m_Display.FoldMargin ;
  bool historyWas = m_Display.ChangeHistory ;

  m_Display = d ;
  // brace highlight
  if (!d.BraceHighlight)
    UpdateBraces () ;                               // clears
  // error text: the marker stays, only the text goes
  if (!d.ShowErrorText)
    Call (SCI_EOLANNOTATIONCLEARALL) ;
  // line numbers
  UpdateLineNumberWidth (true) ;
  // folding: unfold everything before folding is switched off, or the hidden lines would stay hidden
  if (foldWas && !d.FoldMargin)
    Call (SCI_FOLDALL, SC_FOLDACTION_EXPAND) ;
  Call (SCI_SETMARGINWIDTHN, MarginFold, d.FoldMargin ? ScaleForDpi (14, m_Dpi) : 0) ;
  if (foldWas != d.FoldMargin)
  {
    ApplyFoldProperties () ;
    if (d.FoldMargin)
      Call (SCI_COLOURISE, 0, -1) ;                 // the fold levels, now (a property change restyles lazily)
  }
  // the current line, the dark-background colours and the colours of the rest
  ApplyDisplayStyles () ;
  // indentation guides
  Call (SCI_SETINDENTATIONGUIDES, d.IndentGuides ? SC_IV_LOOKBOTH : SC_IV_NONE) ;
  if (!d.IndentGuides)
    Call (SCI_SETHIGHLIGHTGUIDE, 0) ;
  // word wrap
  if ((Call (SCI_GETWRAPMODE) != SC_WRAP_NONE) != d.WordWrap)
  {
    Call (SCI_SETWRAPMODE, d.WordWrap ? SC_WRAP_WORD : SC_WRAP_NONE) ;
    ResetScrollWidth () ;
  }
  // occurrences of the selected word
  UpdateOccurrences () ;
  // change history
  if (historyWas != d.ChangeHistory)
    ApplyChangeHistory () ;
  EnableLeftMargin (m_LeftMargin) ;
  // line endings
  Call (SCI_SETVIEWEOL, d.ShowLineEnds) ;
  // zoom: one zoom for every file
  if (Call (SCI_GETZOOM) != d.Zoom)
    Call (SCI_SETZOOM, d.Zoom) ;
  // drawing technology: DirectWrite only when asked for in the file; Scintilla stays on GDI if DirectWrite cannot start
  int technology = d.Technology == 1 ? SC_TECHNOLOGY_DIRECTWRITE : SC_TECHNOLOGY_DEFAULT ;
  if (Call (SCI_GETTECHNOLOGY) != technology)
    Call (SCI_SETTECHNOLOGY, technology) ;
  // word wrap, the zoom and the error text decide where the text ends (the render shown under it)
  UnderlayTextMoved () ;
}

//------------------------------------------------------------------------------------------------------------------------
// Where the file's text ends, for a render shown beside the text (windows\pvunderlay.h, UnderlayBesideText): the right end
// of the widest line of the whole document, in pixels from the text area's left edge as it is with the view not scrolled
// sideways, plus 18 pixels at 96 dpi. It belongs to the file, not to the lines in view. The lines with the most columns
// are found by a scan of the text that lays nothing out (UnderlayWidestLines); only those are laid out and measured.
// False (in doubt) with word wrap on, with annotations shown (below the lines, or the error text beside its line),
// for a document longer than UnderlayScanLimit bytes, or when the text cannot be read.

static const Sci_Position UnderlayScanLimit = 16 * 1024 * 1024 ;
static const size_t       UnderlayCandidates = 8 ;   // the lines measured: columns and pixels differ in a
                                                      // proportional font, or with bold or wide characters

bool CScintilla::UnderlayTextEdge (int *Edge)
{
  if (Edge == NULL || Call (SCI_GETWRAPMODE) != SC_WRAP_NONE || Call (SCI_ANNOTATIONGETVISIBLE) != ANNOTATION_HIDDEN)
    return (false) ;
  if (Call (SCI_EOLANNOTATIONGETVISIBLE) != EOLANNOTATION_HIDDEN)
  {
    // the editor puts text beside a line only on the error line (SetErrorLine)
    for (Sci_Position line = Call (SCI_MARKERNEXT, 0, 1 << MarkerErrorLine) ; line >= 0 ;
         line = Call (SCI_MARKERNEXT, (uptr_t) (line + 1), 1 << MarkerErrorLine))
      if (Call (SCI_EOLANNOTATIONGETTEXT, (uptr_t) line, 0) > 0)
        return (false) ;
  }
  Sci_Position length = Call (SCI_GETLENGTH) ;
  if (length < 0 || length > UnderlayScanLimit)
    return (false) ;
  const char *text = (const char *) Call (SCI_GETCHARACTERPOINTER) ;
  if (text == NULL && length > 0)
    return (false) ;
  std::vector<povwin::UnderlayLineColumns> lines ;
  povwin::UnderlayWidestLines (text, (size_t) length, (int) Call (SCI_GETTABWIDTH), Call (SCI_GETCODEPAGE) == SC_CP_UTF8,
                               UnderlayCandidates, &lines) ;
  // x of a position is in client pixels: the margins, then the text area's own left margin, less the sideways scroll
  sptr_t left = Call (SCI_GETMARGINLEFT) ;
  int margins = (int) Call (SCI_GETMARGINS) ;
  for (int m = 0 ; m < margins ; m++)
    left += Call (SCI_GETMARGINWIDTHN, m) ;
  sptr_t offset = Call (SCI_GETXOFFSET) ;
  sptr_t widest = 0 ;
  for (size_t i = 0 ; i < lines.size () ; i++)
  {
    sptr_t end = Call (SCI_GETLINEENDPOSITION, (uptr_t) lines [i].Line) ;
    sptr_t x = Call (SCI_POINTXFROMPOSITION, 0, end) + offset - left ;
    if (x > widest)
      widest = x ;
  }
  *Edge = (int) widest + ScaleForDpi (18, m_Dpi) ;
  return (true) ;
}

namespace povwin
{

bool EditUnderlayTextEdge (HWND Window, int *Edge)
{
  for (int i = 0 ; i < EditorCount ; i++)
    if (Editors [i] != NULL && Editors [i]->m_hWnd == Window)
      return (Editors [i]->UnderlayTextEdge (Edge)) ;
  return (false) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The rows on which the render shown under the text is held back (windows\pvunderlay.h, UnderlayRows): every row of the
// caret's line (with CaretLine; all its rows when it is wrapped, the caret's own row when Scintilla highlights only
// that, SCI_GETCARETLINEHIGHLIGHTSUBLINE) and every row that holds a part of a selection, main or additional, stream or
// rectangular (Scintilla keeps a rectangle as one selection a line). A selection that holds nothing counts through its
// line, as the caret's line does, with CaretLine (the editor's carets), and not at all without it (the message pane);
// one that ends at the start of a line holds nothing of that line. Ranges are in the window's pixel rows, measured
// with the direct function (no message is sent for each call). Only what can be seen counts: a selection that lies
// wholly more than FadeLines + 1 rows above or below the view is passed over, and one that reaches that far is cut
// there (its fade cannot reach the view from there); nothing is laid out for it. TextHeight: the height of a row.
// False when the window is no Scintilla window.

namespace
{

struct Direct
{
  SciFnDirect   Function ;
  sptr_t        Pointer ;

  sptr_t operator () (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0) const
  {
    return (Function (Pointer, message, wParam, lParam)) ;
  }
} ;

}

bool UnderlayMeasureRows (HWND Window, bool CaretLine, int FadeLines, UnderlayRows *Rows, int *TextHeight)
{
  Direct                sci ;

  if (Rows == NULL || TextHeight == NULL || Window == NULL || !IsWindow (Window))
    return (false) ;
  sci.Function = (SciFnDirect) SendMessage (Window, SCI_GETDIRECTFUNCTION, 0, 0) ;
  sci.Pointer = (sptr_t) SendMessage (Window, SCI_GETDIRECTPOINTER, 0, 0) ;
  if (sci.Function == NULL || sci.Pointer == 0)
    return (false) ;
  int h = (int) sci (SCI_TEXTHEIGHT, 0) ;
  if (h <= 0)
    return (false) ;
  UnderlayRows rows ;
  *TextHeight = h ;

  // the document lines that can be seen or can fade into view: from the one at the display line FadeLines + 1 above
  // the first in view to the one FadeLines + 1 below the last
  Sci_Position reach = (FadeLines > 0 ? FadeLines : 0) + 1 ;
  Sci_Position top = sci (SCI_GETFIRSTVISIBLELINE) ;
  Sci_Position lines = sci (SCI_GETLINECOUNT) ;
  Sci_Position firstDoc = sci (SCI_DOCLINEFROMVISIBLE, (uptr_t) (top > reach ? top - reach : 0)) ;
  Sci_Position lastDoc = sci (SCI_DOCLINEFROMVISIBLE, (uptr_t) (top + sci (SCI_LINESONSCREEN) + reach)) ;
  if (lastDoc > lines - 1)
    lastDoc = lines - 1 ;
  if (firstDoc > lastDoc)
    firstDoc = lastDoc ;
  // where something reaching beyond those lines is cut: the top of the first, the bottom of the last
  int topLimit = (int) sci (SCI_POINTYFROMPOSITION, 0, sci (SCI_POSITIONFROMLINE, (uptr_t) firstDoc)) ;
  int bottomLimit = (int) sci (SCI_POINTYFROMPOSITION, 0, sci (SCI_POSITIONFROMLINE, (uptr_t) lastDoc)) +
                    (int) sci (SCI_WRAPCOUNT, (uptr_t) lastDoc) * h ;
  bool subLine = sci (SCI_GETCARETLINEHIGHLIGHTSUBLINE) != 0 ;

  // a line as the caret's line counts: all its rows, or the row of Position alone
  auto addLine = [&] (Sci_Position position)
  {
    Sci_Position line = sci (SCI_LINEFROMPOSITION, (uptr_t) position) ;
    if (line < firstDoc || line > lastDoc)
      return ;
    if (subLine)
    {
      int y = (int) sci (SCI_POINTYFROMPOSITION, 0, position) ;
      UnderlayRowsAdd (&rows, y, y + h) ;
      return ;
    }
    int y = (int) sci (SCI_POINTYFROMPOSITION, 0, sci (SCI_POSITIONFROMLINE, (uptr_t) line)) ;
    UnderlayRowsAdd (&rows, y, y + (int) sci (SCI_WRAPCOUNT, (uptr_t) line) * h) ;
  } ;

  // (the main selection's caret, as Scintilla's own highlight takes it: SCI_GETCURRENTPOS is another position while
  // the selection is rectangular)
  if (CaretLine)
    addLine (sci (SCI_GETSELECTIONNCARET, (uptr_t) sci (SCI_GETMAINSELECTION))) ;
  Sci_Position count = sci (SCI_GETSELECTIONS) ;
  for (Sci_Position i = 0 ; i < count ; i++)
  {
    Sci_Position caret = sci (SCI_GETSELECTIONNCARET, (uptr_t) i) ;
    Sci_Position anchor = sci (SCI_GETSELECTIONNANCHOR, (uptr_t) i) ;
    Sci_Position s = caret < anchor ? caret : anchor ;
    Sci_Position e = caret < anchor ? anchor : caret ;
    if (s == e)
    {
      // nothing selected, unless in virtual space (a rectangle's empty line)
      if (sci (SCI_GETSELECTIONNCARETVIRTUALSPACE, (uptr_t) i) == sci (SCI_GETSELECTIONNANCHORVIRTUALSPACE, (uptr_t) i))
      {
        if (CaretLine)
          addLine (s) ;
        continue ;
      }
      Sci_Position line = sci (SCI_LINEFROMPOSITION, (uptr_t) s) ;
      if (line >= firstDoc && line <= lastDoc)
      {
        int y = (int) sci (SCI_POINTYFROMPOSITION, 0, s) ;
        UnderlayRowsAdd (&rows, y, y + h) ;
      }
      continue ;
    }
    Sci_Position ls = sci (SCI_LINEFROMPOSITION, (uptr_t) s) ;
    Sci_Position le = sci (SCI_LINEFROMPOSITION, (uptr_t) e) ;
    // a selection that ends at the start of a line holds nothing of it
    if (le > ls && e == sci (SCI_POSITIONFROMLINE, (uptr_t) le))
    {
      le-- ;
      e = sci (SCI_GETLINEENDPOSITION, (uptr_t) le) ;
    }
    if (le < firstDoc || ls > lastDoc)
      continue ;
    int t = ls < firstDoc ? topLimit : (int) sci (SCI_POINTYFROMPOSITION, 0, s) ;
    int b = le > lastDoc ? bottomLimit : (int) sci (SCI_POINTYFROMPOSITION, 0, e) + h ;
    UnderlayRowsAdd (&rows, t, b) ;
  }
  *Rows = rows ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// The room the text of a file window would have with no message pane under the window (windows\pvunderlaygui.h): the
// place of the render shown under the text, which therefore does not move or change its size when the pane comes or
// goes. It is the window's text area as it would be were the window as much taller as the pane and its splitter take
// (EditUnderlayRoom, editorinterface.cpp). The taller window's scroll bars are worked out, not read off this one
// (windows\pvunderlay.h, UnderlayTallerClient), from what Scintilla goes by: its display lines against the whole lines
// that fit in the height, and the widest line it has seen against the text area's width. So a text that only just fits
// keeps its picture in place when the pane's coming brings a scroll bar on: the bar then covers the picture's edge.
// The window has no border: what it is wider and higher than its client area are its scroll bars.

bool EditUnderlayPlace (HWND Window, UnderlayRect *Place)
{
  Direct                sci ;
  RECT                  client ;
  RECT                  outer ;

  if (Place == NULL || Window == NULL || !IsWindow (Window) || !GetClientRect (Window, &client) || !GetWindowRect (Window, &outer))
    return (false) ;
  sci.Function = (SciFnDirect) SendMessage (Window, SCI_GETDIRECTFUNCTION, 0, 0) ;
  sci.Pointer = (sptr_t) SendMessage (Window, SCI_GETDIRECTPOINTER, 0, 0) ;
  if (sci.Function == NULL || sci.Pointer == 0)
    return (false) ;
  // the text area starts right of the margins and of its own blank left margin, and ends left of its blank right one
  int left = (int) sci (SCI_GETMARGINLEFT) ;
  int margins = (int) sci (SCI_GETMARGINS) ;
  for (int m = 0 ; m < margins ; m++)
    left += (int) sci (SCI_GETMARGINWIDTHN, (uptr_t) m) ;
  int right = (int) sci (SCI_GETMARGINRIGHT) ;

  LONG_PTR style = GetWindowLongPtr (Window, GWL_STYLE) ;
  UnderlayBars bars ;
  bars.ClientWidth = client.right ;
  bars.ClientHeight = client.bottom ;
  bars.VShown = (style & WS_VSCROLL) != 0 ;
  bars.HShown = (style & WS_HSCROLL) != 0 ;
  bars.VWidth = bars.VShown ? (int) (outer.right - outer.left) - client.right : 0 ;
  bars.HHeight = bars.HShown ? (int) (outer.bottom - outer.top) - client.bottom : 0 ;
  bars.VAllowed = sci (SCI_GETVSCROLLBAR) != 0 ;
  bars.HAllowed = sci (SCI_GETHSCROLLBAR) != 0 && sci (SCI_GETWRAPMODE) == SC_WRAP_NONE ;
  bars.Lines = (long long) sci (SCI_VISIBLEFROMDOCLINE, (uptr_t) sci (SCI_GETLINECOUNT)) ;
  // (where the view may scroll on past the last line, the bar is there whenever there are two lines)
  if (sci (SCI_GETENDATLASTLINE) == 0)
    bars.Lines = bars.Lines > 1 ? (long long) 1 << 40 : 0 ;
  bars.LineHeight = (int) sci (SCI_TEXTHEIGHT, 0) ;
  bars.ScrollWidth = (int) sci (SCI_GETSCROLLWIDTH) ;
  bars.Margins = left + right ;
  int width = client.right ;
  int height = client.bottom ;
  UnderlayTallerClient (bars, EditUnderlayRoom (Window), &width, &height) ;
  Place->Left = left ;
  Place->Top = 0 ;
  Place->Right = width - right ;
  Place->Bottom = height ;
  return (true) ;
}

}
// end of namespace povwin

//------------------------------------------------------------------------------------------------------------------------
// SCN_UPDATEUI (TabWndProc calls this for every one, before it drops the scroll-only ones)

void CScintilla::UpdateUI (int Updated)
{
  if ((Updated & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT)) != 0)
    UpdateBraces () ;
  if ((Updated & (SC_UPDATE_SELECTION | SC_UPDATE_CONTENT | SC_UPDATE_V_SCROLL)) != 0)
    UpdateOccurrences () ;
  if ((Updated & SC_UPDATE_CONTENT) != 0)
  {
    UpdateLineNumberWidth (false) ;                 // the line count may have passed a power of ten
    UnderlayTextMoved () ;                          // a line may be longer or shorter now
  }
}

// The brace before the caret (just typed) first, then the one after it. ( ) [ ] { } without a partner are
// bad-lit; < and > are POV-Ray's vector brackets but also "less" and "greater", so they light up only when a partner
// is found on the same line, and are never bad-lit. In a POV-Ray file only operators count: a brace in a comment or a
// string is text
void CScintilla::UpdateBraces (void)
{
  Sci_Position a = -1 ;
  Sci_Position b = -1 ;
  bool         bad = false ;

  if (m_Display.BraceHighlight)
  {
    Sci_Position caret = Call (SCI_GETCURRENTPOS) ;
    Sci_Position length = Call (SCI_GETLENGTH) ;
    bool         styled = m_ColourSyntax && m_Language == tlPOVRay ;
    for (int k = 0 ; k < 2 && a < 0 ; k++)
    {
      Sci_Position p = k == 0 ? caret - 1 : caret ;
      if (p < 0 || p >= length)
        continue ;
      int ch = (int) (unsigned char) Call (SCI_GETCHARAT, p) ;
      if (ch == 0 || strchr ("()[]{}<>", ch) == NULL)
        continue ;
      if (styled)
      {
        if (Call (SCI_GETENDSTYLED) <= p)
          Call (SCI_COLOURISE, Call (SCI_GETENDSTYLED), p + 1) ;
        if (Call (SCI_GETSTYLEAT, p) != SCE_POV_OPERATOR)
          continue ;
      }
      Sci_Position m = Call (SCI_BRACEMATCH, p, 0) ;
      bool angle = ch == '<' || ch == '>' ;
      if (m >= 0 && (!angle || Call (SCI_LINEFROMPOSITION, m) == Call (SCI_LINEFROMPOSITION, p)))
      {
        a = p ;
        b = m ;
      }
      else if (!angle)
      {
        a = p ;
        bad = true ;
      }
    }
  }
  if (a != m_BraceA || b != m_BraceB || bad != m_BraceBad)
  {
    if (bad)
      Call (SCI_BRACEBADLIGHT, a) ;
    else
      Call (SCI_BRACEHIGHLIGHT, a, b) ;             // -1, -1 clears
    m_BraceA = a ;
    m_BraceB = b ;
    m_BraceBad = bad ;
  }
  // the indentation guide of the lit pair
  if (m_Display.IndentGuides)
  {
    int column = 0 ;
    if (a >= 0 && !bad)
      column = (int) min (Call (SCI_GETCOLUMN, a), Call (SCI_GETCOLUMN, b)) ;
    Call (SCI_SETHIGHLIGHTGUIDE, column) ;
  }
}

// The other copies of a selected whole word, in the visible lines only, with SCI_FINDTEXTFULL. Not
// SCI_SEARCHINTARGET: the find and replace commands keep their state in the target
void CScintilla::UpdateOccurrences (void)
{
  if (m_Occurrences != 0)
  {
    Call (SCI_SETINDICATORCURRENT, IndicatorOccurrence) ;
    Call (SCI_INDICATORCLEARRANGE, 0, Call (SCI_GETLENGTH)) ;
    m_Occurrences = 0 ;
  }
  if (!m_Display.HighlightOccurrences || Call (SCI_GETSELECTIONS) != 1 || Call (SCI_SELECTIONISRECTANGLE) != 0)
    return ;
  Sci_Position start = Call (SCI_GETSELECTIONSTART) ;
  Sci_Position end = Call (SCI_GETSELECTIONEND) ;
  if (start == end || end - start >= 100 || Call (SCI_LINEFROMPOSITION, start) != Call (SCI_LINEFROMPOSITION, end))
    return ;
  // one whole word: word characters only, and none just before or after
  if (Call (SCI_WORDENDPOSITION, start, 1) != end || Call (SCI_WORDSTARTPOSITION, end, 1) != start)
    return ;
  std::string word (end - start + 1, '\0') ;
  Sci_TextRangeFull tr = { { start, end }, &word [0] } ;
  Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
  word.resize (end - start) ;

  Sci_Position top = Call (SCI_GETFIRSTVISIBLELINE) ;
  Sci_Position first = Call (SCI_DOCLINEFROMVISIBLE, top) ;
  Sci_Position last = Call (SCI_DOCLINEFROMVISIBLE, top + Call (SCI_LINESONSCREEN) + 1) ;
  Sci_TextToFindFull ft ;
  ft.chrg.cpMin = Call (SCI_POSITIONFROMLINE, first) ;
  ft.chrg.cpMax = Call (SCI_GETLINEENDPOSITION, last) ;
  ft.lpstrText = word.c_str () ;
  Call (SCI_SETINDICATORCURRENT, IndicatorOccurrence) ;
  while (m_Occurrences < 1000 && ft.chrg.cpMin < ft.chrg.cpMax)
  {
    if (Call (SCI_FINDTEXTFULL, SCFIND_MATCHCASE | SCFIND_WHOLEWORD, (sptr_t) &ft) < 0)
      break ;
    Call (SCI_INDICATORFILLRANGE, ft.chrgText.cpMin, ft.chrgText.cpMax - ft.chrgText.cpMin) ;
    m_Occurrences++ ;
    ft.chrg.cpMin = ft.chrgText.cpMax ;
  }
}

// Room for at least five digits ("_99999", the underscore is the gap), measured in the margin's own style, so it
// follows the font and the zoom
int CScintilla::LineNumberWidth (void)
{
  if (!m_Display.LineNumbers)
    return (0) ;
  std::string sample = "_" + std::string (m_LineDigits > 5 ? m_LineDigits : 5, '9') ;
  return ((int) Call (SCI_TEXTWIDTH, STYLE_LINENUMBER, (sptr_t) sample.c_str ())) ;
}

void CScintilla::UpdateLineNumberWidth (bool Force)
{
  int digits = 1 ;

  for (Sci_Position n = Call (SCI_GETLINECOUNT) ; n >= 10 ; n /= 10)
    digits++ ;
  if (!Force && digits == m_LineDigits)
    return ;
  m_LineDigits = digits ;
  int width = LineNumberWidth () ;
  if (Call (SCI_GETMARGINWIDTHN, MarginNumbers) != width)
    Call (SCI_SETMARGINWIDTHN, MarginNumbers, width) ;
}

void CScintilla::OnZoom (void)
{
  m_Display.Zoom = (int) Call (SCI_GETZOOM) ;
  UpdateLineNumberWidth (true) ;
  ResetScrollWidth () ;                             // the lines are wider or narrower now
  UnderlayTextMoved () ;
}

void CScintilla::FoldAll (bool Expand)
{
  if (!Expand && !m_Display.FoldMargin)
  {
    PutStatusMessage ("Fold All needs Editor > Display > Fold Margin") ;
    MessageBeep (MB_ICONEXCLAMATION) ;
    return ;
  }
  if (!Expand)
    Call (SCI_COLOURISE, 0, -1) ;                   // fold levels for the whole file
  Call (SCI_FOLDALL, Expand ? SC_FOLDACTION_EXPAND : SC_FOLDACTION_CONTRACT) ;
}

// What the caret or a selection is about to be put on must not be inside a folded block
void CScintilla::ShowLines (Sci_Position From, Sci_Position To)
{
  Sci_Position first = Call (SCI_LINEFROMPOSITION, min (From, To)) ;
  Sci_Position last = Call (SCI_LINEFROMPOSITION, max (From, To)) ;

  if (last - first > 100)
  {
    Call (SCI_ENSUREVISIBLE, first) ;
    Call (SCI_ENSUREVISIBLE, last) ;
    return ;
  }
  for (Sci_Position line = first ; line <= last ; line++)
    Call (SCI_ENSUREVISIBLE, line) ;
}

//------------------------------------------------------------------------------------------------------------------------
// Scintilla's basic regular expressions, POSIX mode (bare ( ) are groups). Mirrors the main refusals of
// RESearch::Compile (scintilla/src/RESearch.cxx); the code is ours

const char *BasicRegexProblem (const std::string &Pattern)
{
  int depth = 0 ;
  int groups = 0 ;

  for (size_t i = 0 ; i < Pattern.size () ; i++)
  {
    char c = Pattern [i] ;
    if (c == '\\')
    {
      i++ ;                                         // an escaped character, \( and \) included, is literal here
      continue ;
    }
    if (c == '[')
    {
      size_t j = i + 1 ;
      if (j < Pattern.size () && Pattern [j] == '^')
        j++ ;
      if (j < Pattern.size () && Pattern [j] == '-')
        j++ ;
      if (j < Pattern.size () && Pattern [j] == ']')
        j++ ;                                       // "[]...]": the first ] is a member
      while (j < Pattern.size () && Pattern [j] != ']')
        j += Pattern [j] == '\\' ? 2 : 1 ;
      if (j >= Pattern.size ())
        return ("missing ]") ;
      i = j ;
      continue ;
    }
    if ((c == '*' || c == '+' || c == '?') && i == 0)
      return ("nothing to repeat before *, + or ?") ;
    if (c == '(')
    {
      if (++groups > 9)
        return ("more than nine ( ) groups") ;
      if (i + 1 < Pattern.size () && Pattern [i + 1] == ')')
        return ("empty ( )") ;
      depth++ ;
    }
    if (c == ')')
    {
      if (depth == 0)
        return ("unmatched )") ;
      depth-- ;
    }
  }
  return (depth > 0 ? "unmatched (" : NULL) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the menu side: Editor > Display, Text > Zoom, Text > Fold All / Unfold All

static bool *DisplayFlag (EditDisplay &d, WORD Id)
{
  switch (Id)
  {
    case CM_BRACEHIGHLIGHT :        return (&d.BraceHighlight) ;
    case CM_SHOWERRORTEXT :         return (&d.ShowErrorText) ;
    case CM_LINENUMBERS :           return (&d.LineNumbers) ;
    case CM_FOLDMARGIN :            return (&d.FoldMargin) ;
    case CM_HIGHLIGHTLINE :         return (&d.HighlightCurrentLine) ;
    case CM_INDENTGUIDES :          return (&d.IndentGuides) ;
    case CM_WORDWRAP :              return (&d.WordWrap) ;
    case CM_HIGHLIGHTOCCURRENCES :  return (&d.HighlightOccurrences) ;
    case CM_CHANGEHISTORY :         return (&d.ChangeHistory) ;
    case CM_SHOWLINEENDS :          return (&d.ShowLineEnds) ;
    case CM_COMPLETEIDENTIFIERS :   return (&d.CompleteIdentifiers) ;
  }
  return (NULL) ;
}

bool DisplayCommand (WORD Id)
{
  bool *flag = DisplayFlag (EditConfig.Display, Id) ;

  if (flag != NULL)
  {
    // a toggle applies to every open editor at once; HandleCommand writes it to pvedit.ini as soon as this returns
    *flag = !*flag ;
    for (int i = 0 ; i < EditorCount ; i++)
      Editors [i]->SetDisplay (EditConfig.Display) ;
    DisplayUpdateMenu () ;
    if (Id == CM_CHANGEHISTORY && EditConfig.Display.ChangeHistory && Editor != NULL && Editor->Send (SCI_CANUNDO) != 0)
      PutStatusMessage ("Change history starts when this file is next opened (it has changes that can be undone)") ;
    return (true) ;
  }
  if (Editor == NULL)
    return (false) ;
  switch (Id)
  {
    case CM_ZOOMIN :
         Editor->Send (SCI_ZOOMIN) ;
         break ;

    case CM_ZOOMOUT :
         Editor->Send (SCI_ZOOMOUT) ;
         break ;

    case CM_ZOOMRESET :
         Editor->Send (SCI_SETZOOM, 0) ;
         break ;

    case CM_FOLDALL :
    case CM_UNFOLDALL :
         Editor->FoldAll (Id == CM_UNFOLDALL) ;
         return (true) ;

    default :
         return (false) ;
  }
  DisplayZoomChanged () ;                           // SCN_ZOOM does it too; this covers a zoom already at its limit
  return (true) ;
}

// one zoom for every file: the current editor's zoom goes to the others and into [Display] Zoom. The zoom is a setting
// (the Editor Display page has it): a change made here (Text > Zoom, its keys, Ctrl + mouse wheel) is written at once,
// one short write of the one key for each step, as the message pane writes its own zoom. A zoom the program sets from
// the settings (an editor opened, the settings read again, the Preferences dialog) is the value in EditConfig already:
// nothing is written for it.
void DisplayZoomChanged (void)
{
  if (Editor == NULL)
    return ;
  int zoom = (int) Editor->Send (SCI_GETZOOM) ;
  bool changed = zoom != EditConfig.Display.Zoom ;
  EditConfig.Display.Zoom = zoom ;
  for (int i = 0 ; i < EditorCount ; i++)
  {
    if (Editors [i] != Editor && Editors [i]->Send (SCI_GETZOOM) != zoom)
      Editors [i]->Send (SCI_SETZOOM, zoom) ;       // its own SCN_ZOOM stops in TabWndProc (not the current editor)
    Editors [i]->OnZoom () ;
  }
  if (changed)
  {
    CEditIni ini (EditIniFile (EDIT_INI_NAME), "Display") ;
    ini.WriteInt ("Zoom", zoom) ;
  }
}

void DisplayUpdateMenu (void)
{
  for (WORD id = CM_FIRSTDISPLAYTOGGLE ; id <= CM_LASTDISPLAYTOGGLE ; id++)
    CheckMenuItem (id, *DisplayFlag (EditConfig.Display, id)) ;
  EnableMenuItem (CM_FOLDALL, EditConfig.Display.FoldMargin) ;
}

void DisplayMenuShortcuts (void)
{
  for (WORD id = CM_FIRSTDISPLAYTOGGLE ; id <= CM_LASTDISPLAYTOGGLE ; id++)
    SetMenuShortcut (id, id) ;
  for (WORD id = CM_ZOOMIN ; id <= CM_UNFOLDALL ; id++)
    SetMenuShortcut (id, id) ;
}
