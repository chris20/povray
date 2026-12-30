//******************************************************************************
///
/// @file windows/cmedit/editcmds.cpp
///
/// This file is part of the CodeMax editor support code.
///
/// @author Christopher J. Cason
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

// The edit commands added to the Edit, Search, Text and Editor menus. Learned from (no code taken):
// the grouping of Notepad++'s Edit menu (Line Operations, Convert Case, Comment/Uncomment, EOL Conversion, Insert) and
// View menu (Fold Level), seen by running Notepad++ 8 and reading its menus; VS Code's habit of putting "// " at the
// smallest indentation of the lines. The behaviour chosen where editors differ is written beside each command.

#include "cmedit.h"
#include "cscintilla.h"
#include "settings.h"
#include "menusupport.h"
#include "editorinterface.h"
#include "eventhandlers.h"
#include "..\pvedit.h"
#include "cscintilla_res.h"
#include "keymap.h"
#include "editcmds.h"

#include <string>
#include <vector>
#include <algorithm>
#include <climits>

extern CCodeMax         *Editor ;
extern CCodeMax         *Editors [MAX_EDITORS] ;
extern int              EditorCount ;
extern EditConfigStruct EditConfig ;

//------------------------------------------------------------------------------------------------------------------------
// small helpers

static std::string Range (CScintilla *e, Sci_Position Start, Sci_Position End)
{
  if (End <= Start)
    return ("") ;
  std::string s (End - Start + 1, '\0') ;
  Sci_TextRangeFull tr = { { Start, End }, &s [0] } ;
  e->Send (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &tr) ;
  s.resize (End - Start) ;
  return (s) ;
}

static std::string LineText (CScintilla *e, Sci_Position Line)
{
  return (Range (e, e->Send (SCI_POSITIONFROMLINE, Line), e->Send (SCI_GETLINEENDPOSITION, Line))) ;
}

static const char *EolText (CScintilla *e)
{
  switch (e->Send (SCI_GETEOLMODE))
  {
    case SC_EOL_CR : return ("\r") ;
    case SC_EOL_LF : return ("\n") ;
  }
  return ("\r\n") ;
}

static bool Refuse (const char *Why)
{
  if (Why != NULL)
    PutStatusMessage (Why) ;
  MessageBeep (MB_ICONEXCLAMATION) ;
  return (false) ;
}

// the whole of every selection (a rectangular selection is one selection per line)
static void SelectionSpan (CScintilla *e, Sci_Position &Start, Sci_Position &End)
{
  int n = (int) e->Send (SCI_GETSELECTIONS) ;

  Start = e->Send (SCI_GETSELECTIONNSTART, 0) ;
  End = e->Send (SCI_GETSELECTIONNEND, 0) ;
  for (int i = 1 ; i < n ; i++)
  {
    Start = min (Start, (Sci_Position) e->Send (SCI_GETSELECTIONNSTART, i)) ;
    End = max (End, (Sci_Position) e->Send (SCI_GETSELECTIONNEND, i)) ;
  }
}

static bool HasSelection (CScintilla *e)
{
  Sci_Position s, t ;
  SelectionSpan (e, s, t) ;
  return (s != t) ;
}

// The lines a line command works on. With a selection: its lines, but not a last line the selection only touches at
// column 0. Without one: the caret line, or (WholeIfEmpty) every line of the document.
static void LinesOf (CScintilla *e, bool WholeIfEmpty, Sci_Position &First, Sci_Position &Last)
{
  Sci_Position start, end ;

  SelectionSpan (e, start, end) ;
  if (start == end)
  {
    if (WholeIfEmpty)
    {
      First = 0 ;
      Last = e->Send (SCI_GETLINECOUNT) - 1 ;
      // a file that ends with a line end has an empty last line: it is not one of the file's lines to sort or sift
      if (Last > 0 && e->Send (SCI_POSITIONFROMLINE, Last) == e->Send (SCI_GETLENGTH))
        Last-- ;
      return ;
    }
    First = Last = e->Send (SCI_LINEFROMPOSITION, e->Send (SCI_GETCURRENTPOS)) ;
    return ;
  }
  First = e->Send (SCI_LINEFROMPOSITION, start) ;
  Last = e->Send (SCI_LINEFROMPOSITION, end) ;
  if (Last > First && end == e->Send (SCI_POSITIONFROMLINE, Last))
    Last-- ;
}

static std::vector<std::string> GetLines (CScintilla *e, Sci_Position First, Sci_Position Last)
{
  std::vector<std::string> lines ;
  for (Sci_Position l = First ; l <= Last ; l++)
    lines.push_back (LineText (e, l)) ;
  return (lines) ;
}

// Lines First..Last become Lines (their line ends in the document's mode). Nothing is touched if they are the same, so
// an unchanged document stays unmodified and gets no undo step. Returns whether the document changed.
static bool PutLines (CScintilla *e, Sci_Position First, Sci_Position Last, const std::vector<std::string> &Lines, bool Select)
{
  std::vector<std::string> old = GetLines (e, First, Last) ;
  if (old == Lines)
    return (false) ;
  Sci_Position count = e->Send (SCI_GETLINECOUNT) ;
  Sci_Position start = e->Send (SCI_POSITIONFROMLINE, First) ;
  Sci_Position end = e->Send (SCI_GETLINEENDPOSITION, Last) ;
  std::string  text ;
  for (size_t i = 0 ; i < Lines.size () ; i++)
    text += (i ? EolText (e) : "") + Lines [i] ;
  if (Lines.empty ())
  {
    // the lines go with their line ends: the one after them, or for the last lines of the file the one before
    if (Last + 1 < count)
      end = e->Send (SCI_POSITIONFROMLINE, Last + 1) ;
    else if (First > 0)
      start = e->Send (SCI_GETLINEENDPOSITION, First - 1) ;
  }
  e->Send (SCI_BEGINUNDOACTION) ;
  e->Send (SCI_SETTARGETRANGE, start, end) ;
  e->Send (SCI_REPLACETARGET, text.size (), (sptr_t) text.c_str ()) ;
  e->Send (SCI_ENDUNDOACTION) ;
  if (Select && !Lines.empty ())
    e->Send (SCI_SETSEL, e->Send (SCI_POSITIONFROMLINE, First), e->Send (SCI_GETLINEENDPOSITION, First + Lines.size () - 1)) ;
  else
  {
    Sci_Position line = min (First, (Sci_Position) e->Send (SCI_GETLINECOUNT) - 1) ;
    e->Send (SCI_GOTOPOS, e->Send (SCI_POSITIONFROMLINE, line)) ;
  }
  return (true) ;
}

static bool IsBlank (const std::string &s)
{
  return (s.find_first_not_of (" \t") == std::string::npos) ;
}

static int DocCodePage (CScintilla *e)
{
  return (e->Send (SCI_GETCODEPAGE) == SC_CP_UTF8 ? CP_UTF8 : CP_ACP) ;
}

static std::wstring Widen (const std::string &s, int CodePage)
{
  if (s.empty ())
    return (L"") ;
  int n = MultiByteToWideChar (CodePage, 0, s.data (), (int) s.size (), NULL, 0) ;
  std::wstring w (n, L'\0') ;
  MultiByteToWideChar (CodePage, 0, s.data (), (int) s.size (), &w [0], n) ;
  return (w) ;
}

static std::string Narrow (const std::wstring &w, int CodePage)
{
  if (w.empty ())
    return ("") ;
  int n = WideCharToMultiByte (CodePage, 0, w.data (), (int) w.size (), NULL, 0, NULL, NULL) ;
  std::string s (n, '\0') ;
  WideCharToMultiByte (CodePage, 0, w.data (), (int) w.size (), &s [0], n, NULL, NULL) ;
  return (s) ;
}

// a file name (system code page) as document text
static std::string ToDoc (CScintilla *e, const char *Ansi)
{
  if (DocCodePage (e) == CP_UTF8)
    return (Narrow (Widen (Ansi, CP_ACP), CP_UTF8)) ;
  return (Ansi) ;
}

//------------------------------------------------------------------------------------------------------------------------
// case

// Title case: the first letter of every word upper case, the others lower case. A word is a run of letters, digits and
// apostrophes ("don't" stays one word), as most editors' "Proper Case" does.
std::string EditTitleCase (const std::string &Text, int CodePage)
{
  std::wstring w = Widen (Text, CodePage) ;
  bool         inWord = false ;

  for (size_t i = 0 ; i < w.size () ; i++)
  {
    wchar_t c = w [i] ;
    if (IsCharAlphaW (c))
    {
      wchar_t s [2] = { c, 0 } ;
      if (inWord)
        CharLowerW (s) ;
      else
        CharUpperW (s) ;
      w [i] = s [0] ;
      inWord = true ;
    }
    else
      inWord = IsCharAlphaNumericW (c) || (inWord && c == L'\'') ;
  }
  return (Narrow (w, CodePage)) ;
}

std::string EditInvertCase (const std::string &Text, int CodePage)
{
  std::wstring w = Widen (Text, CodePage) ;

  for (size_t i = 0 ; i < w.size () ; i++)
  {
    wchar_t s [2] = { w [i], 0 } ;
    if (IsCharUpperW (s [0]))
      CharLowerW (s) ;
    else if (IsCharLowerW (s [0]))
      CharUpperW (s) ;
    w [i] = s [0] ;
  }
  return (Narrow (w, CodePage)) ;
}

// every selection (so a rectangular one works line by line), one undo step; the selections are kept
static bool ConvertSelections (CScintilla *e, bool Title)
{
  int  n = (int) e->Send (SCI_GETSELECTIONS) ;
  int  cp = DocCodePage (e) ;
  bool changed = false ;

  if (!HasSelection (e))
    return (Refuse ("Select the text to convert first")) ;
  e->Send (SCI_BEGINUNDOACTION) ;
  for (int i = 0 ; i < n ; i++)
  {
    Sci_Position s = e->Send (SCI_GETSELECTIONNSTART, i) ;
    Sci_Position t = e->Send (SCI_GETSELECTIONNEND, i) ;
    std::string  old = Range (e, s, t) ;
    std::string  now = Title ? EditTitleCase (old, cp) : EditInvertCase (old, cp) ;
    if (now == old)
      continue ;
    // the same length in bytes for every letter Windows maps, so the other selections stay where they are; if a
    // conversion changes the length (a few letters do in UTF-8), the later selections move with the text
    e->Send (SCI_SETTARGETRANGE, s, t) ;
    e->Send (SCI_REPLACETARGET, now.size (), (sptr_t) now.c_str ()) ;
    changed = true ;
  }
  e->Send (SCI_ENDUNDOACTION) ;
  return (changed) ;
}

//------------------------------------------------------------------------------------------------------------------------
// line operations

static bool SortLines (CScintilla *e, bool Descending)
{
  Sci_Position first, last ;

  // the selected lines, or every line when nothing is selected (as Notepad++ does). Order: ignoring case, and lines that
  // differ only in case keep the order of plain byte comparison (so the result does not depend on where they were)
  LinesOf (e, true, first, last) ;
  std::vector<std::string> lines = GetLines (e, first, last) ;
  std::stable_sort (lines.begin (), lines.end (), [] (const std::string &a, const std::string &b)
  {
    int c = _stricmp (a.c_str (), b.c_str ()) ;
    return (c != 0 ? c < 0 : strcmp (a.c_str (), b.c_str ()) < 0) ;
  }) ;
  if (Descending)
    std::reverse (lines.begin (), lines.end ()) ;
  return (PutLines (e, first, last, lines, first != last && HasSelection (e))) ;
}

static bool RemoveDuplicateLines (CScintilla *e)
{
  Sci_Position             first, last ;
  std::vector<std::string> out ;

  // the first of each set of identical lines stays (exact comparison, case and white space count)
  LinesOf (e, true, first, last) ;
  std::vector<std::string> lines = GetLines (e, first, last) ;
  for (size_t i = 0 ; i < lines.size () ; i++)
    if (std::find (out.begin (), out.end (), lines [i]) == out.end ())
      out.push_back (lines [i]) ;
  return (PutLines (e, first, last, out, HasSelection (e))) ;
}

static bool RemoveBlankLines (CScintilla *e)
{
  Sci_Position             first, last ;
  std::vector<std::string> out ;

  // empty lines and lines of nothing but spaces and tabs
  LinesOf (e, true, first, last) ;
  std::vector<std::string> lines = GetLines (e, first, last) ;
  for (size_t i = 0 ; i < lines.size () ; i++)
    if (!IsBlank (lines [i]))
      out.push_back (lines [i]) ;
  if (out.size () == lines.size ())
    return (false) ;
  return (PutLines (e, first, last, out, HasSelection (e) && !out.empty ())) ;
}

static bool TrimTrailing (CScintilla *e)
{
  Sci_Position first, last ;
  bool         changed = false ;

  // line by line, so bookmarks and the error marker stay on their lines
  LinesOf (e, true, first, last) ;
  for (Sci_Position l = first ; l <= last ; l++)
  {
    Sci_Position start = e->Send (SCI_POSITIONFROMLINE, l) ;
    Sci_Position end = e->Send (SCI_GETLINEENDPOSITION, l) ;
    Sci_Position p = end ;
    while (p > start && (e->Send (SCI_GETCHARAT, p - 1) == ' ' || e->Send (SCI_GETCHARAT, p - 1) == '\t'))
      p-- ;
    if (p == end)
      continue ;
    if (!changed)
      e->Send (SCI_BEGINUNDOACTION) ;
    changed = true ;
    e->Send (SCI_DELETERANGE, p, end - p) ;
  }
  if (changed)
    e->Send (SCI_ENDUNDOACTION) ;
  return (changed) ;
}

static bool JoinLines (CScintilla *e)
{
  Sci_Position first, last ;

  // the selected lines, or the caret line and the next. Each joined line loses its leading white space and is joined
  // with one space, unless either side is empty (Notepad++ and Vim do much the same)
  LinesOf (e, false, first, last) ;
  if (first == last)
    last = first + 1 ;
  if (last >= e->Send (SCI_GETLINECOUNT))
    return (Refuse ("No next line to join")) ;
  std::vector<std::string> lines = GetLines (e, first, last) ;
  std::string joined = lines [0] ;
  for (size_t i = 1 ; i < lines.size () ; i++)
  {
    size_t b = lines [i].find_first_not_of (" \t") ;
    std::string part = b == std::string::npos ? "" : lines [i].substr (b) ;
    while (!joined.empty () && (joined.back () == ' ' || joined.back () == '\t') && !part.empty ())
      joined.pop_back () ;
    if (!joined.empty () && !part.empty ())
      joined += ' ' ;
    joined += part ;
  }
  std::vector<std::string> out (1, joined) ;
  Sci_Position caretAt = (Sci_Position) lines [0].size () ;
  if (!PutLines (e, first, last, out, false))
    return (false) ;
  e->Send (SCI_GOTOPOS, e->Send (SCI_POSITIONFROMLINE, first) + caretAt) ;   // where the first join happened
  return (true) ;
}

static bool BlankLineBelow (CScintilla *e)
{
  // an empty line after the caret line, caret on it (the pair of Open a Line Above)
  Sci_Position line = e->Send (SCI_LINEFROMPOSITION, e->Send (SCI_GETCURRENTPOS)) ;
  Sci_Position at = e->Send (SCI_GETLINEENDPOSITION, line) ;
  e->Send (SCI_INSERTTEXT, at, (sptr_t) EolText (e)) ;
  e->Send (SCI_GOTOPOS, e->Send (SCI_POSITIONFROMLINE, line + 1)) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// comments

std::string EditCommentToken (CScintilla *e)
{
  switch (e->GetLanguage ())
  {
    case tlPOVRay :
    case tlCCpp :
    case tlJava :
         return ("//") ;
    case tlINI :
         return (";") ;
  }
  return ("") ;
}

static bool HasBlockComments (CScintilla *e)
{
  return (EditCommentToken (e) == "//") ;
}

// The token at the line's indentation, or -1. With Space, a space after it counts too (what Comment adds).
static Sci_Position CommentAt (CScintilla *e, Sci_Position Line, const std::string &Token, bool &Space)
{
  Sci_Position p = e->Send (SCI_GETLINEINDENTPOSITION, Line) ;
  Sci_Position end = e->Send (SCI_GETLINEENDPOSITION, Line) ;
  if (Range (e, p, min (end, p + (Sci_Position) Token.size ())) != Token)
    return (-1) ;
  Space = p + (Sci_Position) Token.size () < end && e->Send (SCI_GETCHARAT, p + Token.size ()) == ' ' ;
  return (p) ;
}

static bool RemoveLineComments (CScintilla *e, Sci_Position First, Sci_Position Last, const std::string &Token)
{
  bool changed = false ;

  for (Sci_Position l = First ; l <= Last ; l++)
  {
    bool space ;
    Sci_Position p = CommentAt (e, l, Token, space) ;
    if (p < 0)
      continue ;
    if (!changed)
      e->Send (SCI_BEGINUNDOACTION) ;
    changed = true ;
    e->Send (SCI_DELETERANGE, p, Token.size () + (space ? 1 : 0)) ;
  }
  if (changed)
    e->Send (SCI_ENDUNDOACTION) ;
  return (changed) ;
}

static bool ToggleLineComment (CScintilla *e)
{
  std::string  token = EditCommentToken (e) ;
  Sci_Position first, last ;
  bool         all = true ;
  bool         any = false ;
  int          indent = INT_MAX ;

  if (token == "")
    return (Refuse ("This kind of file has no line comment")) ;
  // VS Code's way: blank lines are left alone; if every other line is commented, the comments go; else "// " goes in
  // at the smallest indentation of the lines, so the commented block keeps its shape
  LinesOf (e, false, first, last) ;
  for (Sci_Position l = first ; l <= last ; l++)
  {
    if (IsBlank (LineText (e, l)))
      continue ;
    bool space ;
    any = true ;
    all &= CommentAt (e, l, token, space) >= 0 ;
    indent = min (indent, (int) e->Send (SCI_GETLINEINDENTATION, l)) ;
  }
  if (!any)
    return (Refuse ("Nothing to comment on the line")) ;
  if (all)
    return (RemoveLineComments (e, first, last, token)) ;
  std::string add = token + " " ;
  e->Send (SCI_BEGINUNDOACTION) ;
  for (Sci_Position l = first ; l <= last ; l++)
    if (!IsBlank (LineText (e, l)))
      e->Send (SCI_INSERTTEXT, e->Send (SCI_FINDCOLUMN, l, indent), (sptr_t) add.c_str ()) ;
  e->Send (SCI_ENDUNDOACTION) ;
  return (true) ;
}

static bool BlockComment (CScintilla *e)
{
  if (!HasBlockComments (e))
    return (Refuse ("This kind of file has no block comment")) ;
  if (e->Send (SCI_GETSELECTIONS) != 1 || e->Send (SCI_SELECTIONISRECTANGLE) != 0)
    return (Refuse ("Block Comment needs one ordinary selection")) ;
  Sci_Position s = e->Send (SCI_GETSELECTIONSTART) ;
  Sci_Position t = e->Send (SCI_GETSELECTIONEND) ;
  if (s == t)
    return (Refuse ("Select the text to comment first")) ;
  e->Send (SCI_BEGINUNDOACTION) ;
  e->Send (SCI_INSERTTEXT, t, (sptr_t) " */") ;
  e->Send (SCI_INSERTTEXT, s, (sptr_t) "/* ") ;
  e->Send (SCI_ENDUNDOACTION) ;
  e->Send (SCI_SETSEL, s, t + 6) ;
  return (true) ;
}

static bool Uncomment (CScintilla *e)
{
  // a selection that is one /* ... */ comment loses its markers; otherwise the selected lines (or the caret line) lose
  // their line comments
  if (e->Send (SCI_GETSELECTIONS) == 1 && HasBlockComments (e))
  {
    Sci_Position s = e->Send (SCI_GETSELECTIONSTART) ;
    Sci_Position t = e->Send (SCI_GETSELECTIONEND) ;
    std::string  text = Range (e, s, t) ;
    size_t       b = text.find_first_not_of (" \t\r\n") ;
    size_t       x = text.find_last_not_of (" \t\r\n") ;
    if (b != std::string::npos && x - b >= 3 && text.compare (b, 2, "/*") == 0 && text.compare (x - 1, 2, "*/") == 0)
    {
      size_t open = 2 + (b + 2 < x - 1 && text [b + 2] == ' ' ? 1 : 0) ;
      size_t close = 2 + (x >= 2 && text [x - 2] == ' ' && x - 2 >= b + open ? 1 : 0) ;
      e->Send (SCI_BEGINUNDOACTION) ;
      e->Send (SCI_DELETERANGE, s + x + 1 - close, close) ;
      e->Send (SCI_DELETERANGE, s + b, open) ;
      e->Send (SCI_ENDUNDOACTION) ;
      e->Send (SCI_SETSEL, s, t - open - close) ;
      return (true) ;
    }
  }
  std::string  token = EditCommentToken (e) ;
  Sci_Position first, last ;
  if (token == "")
    return (Refuse ("This kind of file has no comments")) ;
  LinesOf (e, false, first, last) ;
  if (!RemoveLineComments (e, first, last, token))
    return (Refuse ("No comment to remove")) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// selection

static bool SelectWord (CScintilla *e)
{
  Sci_Position caret = e->Send (SCI_GETCURRENTPOS) ;
  Sci_Position s = e->Send (SCI_WORDSTARTPOSITION, caret, 1) ;
  Sci_Position t = e->Send (SCI_WORDENDPOSITION, caret, 1) ;
  if (s == t)
    return (Refuse ("No word at the caret")) ;
  e->Send (SCI_SETSEL, s, t) ;
  return (true) ;
}

// a brace the lexer counts as one (in a POV-Ray file, not one in a comment or a string)
static bool IsCodeBrace (CScintilla *e, Sci_Position p)
{
  if (e->GetLanguage () != tlPOVRay || !e->IsColorSyntaxEnabled ())
    return (true) ;
  if (e->Send (SCI_GETENDSTYLED) <= p)
    e->Send (SCI_COLOURISE, e->Send (SCI_GETENDSTYLED), p + 1) ;
  return (e->Send (SCI_GETSTYLEAT, p) == SCE_POV_OPERATOR) ;
}

static bool SelectToBrace (CScintilla *e)
{
  // the brace at the caret (or just before it) to its partner, both included
  Sci_Position caret = e->Send (SCI_GETCURRENTPOS) ;
  for (int k = 0 ; k < 2 ; k++)
  {
    Sci_Position p = k == 0 ? caret : caret - 1 ;
    if (p < 0 || p >= e->Send (SCI_GETLENGTH))
      continue ;
    int ch = (int) e->Send (SCI_GETCHARAT, p) ;
    if (strchr ("()[]{}<>", ch) == NULL || ch == 0 || !IsCodeBrace (e, p))
      continue ;
    Sci_Position m = e->Send (SCI_BRACEMATCH, p, 0) ;
    if (m < 0)
      continue ;
    e->ShowLines (p, m) ;
    if (m > p)
      e->Send (SCI_SETSEL, p, m + 1) ;
    else
      e->Send (SCI_SETSEL, p + 1, m) ;            // the caret goes to the partner, as Go to Matching Brace does
    return (true) ;
  }
  return (Refuse ("No matching brace at the caret")) ;
}

static bool SelectBlock (CScintilla *e)
{
  // the { } block round the selection; again, the block round that one
  Sci_Position s = e->Send (SCI_GETSELECTIONSTART) ;
  Sci_Position t = e->Send (SCI_GETSELECTIONEND) ;
  int          depth = 0 ;

  // (when the selection is already a whole block it starts at its '{', so the scan below starts outside it)
  for (Sci_Position p = s - 1 ; p >= 0 ; p--)
  {
    int ch = (int) e->Send (SCI_GETCHARAT, p) ;
    if ((ch != '{' && ch != '}') || !IsCodeBrace (e, p))
      continue ;
    if (ch == '}')
    {
      depth++ ;
      continue ;
    }
    if (depth > 0)
    {
      depth-- ;
      continue ;
    }
    Sci_Position m = e->Send (SCI_BRACEMATCH, p, 0) ;
    if (m < 0 || m + 1 < t)
      continue ;
    e->ShowLines (p, m) ;
    e->Send (SCI_SETSEL, p, m + 1) ;
    return (true) ;
  }
  return (Refuse ("No enclosing { } block")) ;
}

//------------------------------------------------------------------------------------------------------------------------
// marks

int EditMarkCount (CScintilla *e)
{
  int          n = 0 ;
  Sci_Position length = e->Send (SCI_GETLENGTH) ;

  for (Sci_Position p = 0 ; p < length ; )
  {
    Sci_Position end = e->Send (SCI_INDICATOREND, IndicatorMark, p) ;
    if (e->Send (SCI_INDICATORVALUEAT, IndicatorMark, p) != 0)
      n++ ;
    if (end <= p)
      break ;
    p = end ;
  }
  return (n) ;
}

static void ClearMarks (CScintilla *e)
{
  e->Send (SCI_SETINDICATORCURRENT, IndicatorMark) ;
  e->Send (SCI_INDICATORCLEARRANGE, 0, e->Send (SCI_GETLENGTH)) ;
}

// every occurrence of the selection (one line) or the word at the caret, in the whole file; case counts, and a word
// from the caret matches whole words only
int EditMarkAll (CScintilla *e)
{
  Sci_Position s = e->Send (SCI_GETSELECTIONSTART) ;
  Sci_Position t = e->Send (SCI_GETSELECTIONEND) ;
  int          flags = SCFIND_MATCHCASE ;
  int          n = 0 ;

  if (s == t || e->Send (SCI_LINEFROMPOSITION, s) != e->Send (SCI_LINEFROMPOSITION, t))
  {
    Sci_Position caret = e->Send (SCI_GETCURRENTPOS) ;
    s = e->Send (SCI_WORDSTARTPOSITION, caret, 1) ;
    t = e->Send (SCI_WORDENDPOSITION, caret, 1) ;
    flags |= SCFIND_WHOLEWORD ;
  }
  ClearMarks (e) ;
  if (s == t)
    return (0) ;
  std::string what = Range (e, s, t) ;
  e->Send (SCI_INDICSETSTYLE, IndicatorMark, INDIC_ROUNDBOX) ;
  e->Send (SCI_INDICSETUNDER, IndicatorMark, 1) ;
  e->Send (SCI_INDICSETALPHA, IndicatorMark, 90) ;
  e->Send (SCI_INDICSETOUTLINEALPHA, IndicatorMark, 200) ;
  e->Send (SCI_INDICSETFORE, IndicatorMark, RGB (0, 160, 255)) ;
  e->Send (SCI_SETINDICATORCURRENT, IndicatorMark) ;
  Sci_TextToFindFull ft ;
  ft.chrg.cpMin = 0 ;
  ft.chrg.cpMax = e->Send (SCI_GETLENGTH) ;
  ft.lpstrText = what.c_str () ;
  while (ft.chrg.cpMin < ft.chrg.cpMax && n < 100000)
  {
    if (e->Send (SCI_FINDTEXTFULL, flags, (sptr_t) &ft) < 0 || ft.chrgText.cpMax <= ft.chrgText.cpMin)
      break ;
    e->Send (SCI_INDICATORFILLRANGE, ft.chrgText.cpMin, ft.chrgText.cpMax - ft.chrgText.cpMin) ;
    n++ ;
    ft.chrg.cpMin = ft.chrgText.cpMax ;
  }
  return (n) ;
}

//------------------------------------------------------------------------------------------------------------------------
// folding

static bool FoldingOn (CScintilla *e)
{
  if (!e->GetDisplay ().FoldMargin)
    return (Refuse ("Folding needs Editor > Display > Fold Margin")) ;
  e->Send (SCI_COLOURISE, 0, -1) ;                  // fold levels for the whole file
  return (true) ;
}

static bool ToggleFold (CScintilla *e)
{
  if (!FoldingOn (e))
    return (false) ;
  Sci_Position line = e->Send (SCI_LINEFROMPOSITION, e->Send (SCI_GETCURRENTPOS)) ;
  if ((e->Send (SCI_GETFOLDLEVEL, line) & SC_FOLDLEVELHEADERFLAG) == 0)
    line = e->Send (SCI_GETFOLDPARENT, line) ;
  if (line < 0)
    return (Refuse ("The caret is not in a block that folds")) ;
  e->Send (SCI_TOGGLEFOLD, line) ;
  if (e->Send (SCI_GETFOLDEXPANDED, line) == 0)
    e->Send (SCI_GOTOLINE, line) ;                  // the caret must not stay in hidden lines
  return (true) ;
}

// Fold Level n: every block at depth n (1 = the outermost) folded, the ones outside it open (Notepad++'s meaning)
static bool FoldLevel (CScintilla *e, int Level)
{
  if (!FoldingOn (e))
    return (false) ;
  e->Send (SCI_FOLDALL, SC_FOLDACTION_EXPAND) ;
  Sci_Position count = e->Send (SCI_GETLINECOUNT) ;
  for (Sci_Position l = 0 ; l < count ; l++)
  {
    int lev = (int) e->Send (SCI_GETFOLDLEVEL, l) ;
    if ((lev & SC_FOLDLEVELHEADERFLAG) != 0 && (lev & SC_FOLDLEVELNUMBERMASK) - SC_FOLDLEVELBASE == Level - 1)
      e->Send (SCI_FOLDLINE, l, SC_FOLDACTION_CONTRACT) ;
  }
  Sci_Position caret = e->Send (SCI_LINEFROMPOSITION, e->Send (SCI_GETCURRENTPOS)) ;
  if (e->Send (SCI_GETLINEVISIBLE, caret) == 0)
  {
    Sci_Position parent = caret ;
    while (parent >= 0 && e->Send (SCI_GETLINEVISIBLE, parent) == 0)
      parent = e->Send (SCI_GETFOLDPARENT, parent) ;
    e->Send (SCI_GOTOLINE, parent < 0 ? 0 : parent) ;
  }
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// insert

// ISO 8601 order, which reads the same everywhere and sorts; the time to the minute
std::string EditDateTimeText (const SYSTEMTIME &t)
{
  char buf [32] ;
  sprintf (buf, "%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute) ;
  return (buf) ;
}

static bool InsertText (CScintilla *e, const std::string &Text)
{
  if (Text.empty ())
    return (false) ;
  e->Send (SCI_REPLACESEL, 0, (sptr_t) Text.c_str ()) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// line ends

static bool ConvertEols (CScintilla *e, int Mode)
{
  // every line end of the file (Scintilla changes only those that differ); new lines typed from now on use it too
  e->Send (SCI_BEGINUNDOACTION) ;
  e->Send (SCI_CONVERTEOLS, Mode) ;
  e->Send (SCI_ENDUNDOACTION) ;
  e->Send (SCI_SETEOLMODE, Mode) ;
  PutStatusMessage (Mode == SC_EOL_LF ? "Line ends are now LF (Unix)" : "Line ends are now CR LF (Windows)") ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// the table of commands: which ones need a selection

typedef struct
{
  WORD  Id ;
  BYTE  NeedsSelection ;
} EditCmdInfo ;

static const EditCmdInfo CmdInfo [] =
{
  { CM_LINEDUPLICATE, 0 }, { CM_LINEDELETE, 0 }, { CM_LINEMOVEUP, 0 }, { CM_LINEMOVEDOWN, 0 },
  { CM_LINETRANSPOSE, 0 }, { CM_LINEJOIN, 0 }, { CM_LINEBLANKABOVE, 0 }, { CM_LINEBLANKBELOW, 0 },
  { CM_LINESORTASC, 0 }, { CM_LINESORTDESC, 0 }, { CM_LINEDEDUP, 0 }, { CM_LINEREMOVEBLANK, 0 },
  { CM_LINETRIMTRAILING, 0 }, { CM_TITLECASE, 1 }, { CM_INVERTCASE, 1 }, { CM_COMMENTTOGGLE, 0 },
  { CM_COMMENTBLOCK, 1 }, { CM_UNCOMMENT, 0 }, { CM_SELECTWORD, 0 }, { CM_SELECTLINE, 0 },
  { CM_SELECTTOBRACE, 0 }, { CM_SELECTBLOCK, 0 }, { CM_FINDPREVIOUS, 0 }, { CM_FINDWORDNEXT, 0 },
  { CM_FINDWORDPREV, 0 }, { CM_MARKALL, 0 }, { CM_CLEARMARKS, 0 }, { CM_TOGGLEFOLD, 0 },
  { CM_FOLDLEVEL1, 0 }, { CM_FOLDLEVEL2, 0 }, { CM_FOLDLEVEL3, 0 }, { CM_INSERTDATETIME, 0 },
  { CM_INSERTFILENAME, 0 }, { CM_INSERTFILEPATH, 0 }, { CM_EOLCRLF, 0 }, { CM_EOLLF, 0 },
  { CM_SYNTAXHIGHLIGHT, 0 }, { CM_BOOKMARKMARGIN, 0 },
} ;

static const EditCmdInfo *Info (WORD Id)
{
  for (size_t i = 0 ; i < sizeof (CmdInfo) / sizeof (CmdInfo [0]) ; i++)
    if (CmdInfo [i].Id == Id)
      return (&CmdInfo [i]) ;
  return (NULL) ;
}

int EditCmdMenuRow (WORD Id)
{
  for (int i = 0 ; i < EditCommandCount ; i++)
    if (EditCommands [i].MenuCmd == Id && EditCommands [i].Post != Id)
      return (i) ;
  return (-1) ;
}

//------------------------------------------------------------------------------------------------------------------------
// a text that cannot be changed

// (The numbers CODEMAX_CMD_* are not asked for: the main window's controls can have the same ones.)
int EditCmdRow (WORD Id)
{
  int row = Id == 0 ? -1 : FindCommandByPost (Id) ;

  if (row < 0 && Id >= CM_FIRSTEDITCMD && Id <= CM_LASTEDITCMD)
    row = EditCmdMenuRow (Id) ;
  for (int i = 0 ; row < 0 && i < MenuShortcutCount ; i++)
    if (MenuShortcuts [i].Item == Id)
      row = EditCmdMenuRow (MenuShortcuts [i].Command) ;
  return (row) ;
}

// a command of the category Edit changes the text unless it is named here, and one of another category only if it is
bool EditRowChanges (int Row)
{
  const EditCommand &c = EditCommands [Row] ;

  switch (c.Sci)
  {
    case SCI_COPY :
    case SCI_COPYALLOWLINE :
    case SCI_LINECOPY :
    case SCI_EDITTOGGLEOVERTYPE :
    case SCI_CANCEL :
         return (false) ;
  }
  switch (c.Post)
  {
    case CM_COMPLETEIDENTIFIERS :                   // a setting
         return (false) ;
    case CM_SAVE :
    case CM_REPLACE :
         return (true) ;
    case CM_PLAYLASTMACRO :
         return (MacroChanges (Macros [MACRO_LAST])) ;
  }
  if (c.Post >= CM_PLAYMACRO1 && c.Post <= CM_PLAYMACRO10)
    return (MacroChanges (Macros [(c.Post - CM_PLAYMACRO1) / (CM_PLAYMACRO2 - CM_PLAYMACRO1)])) ;
  return (c.Category == ccEdit) ;
}

bool EditCmdChanges (WORD Id)
{
  if (Id >= CM_FIRSTINSERTMENUITEM && Id <= CM_LASTINSERTMENUITEM)
    return (true) ;
  int row = EditCmdRow (Id) ;
  return (row >= 0 && EditRowChanges (row)) ;
}

void EditSayReadOnly (void)
{
  PutStatusMessage ("This file is read-only.") ;
}

//------------------------------------------------------------------------------------------------------------------------

bool EditCmdEnabled (CScintilla *e, WORD Id)
{
  const EditCmdInfo *info = Info (Id) ;

  if (info == NULL)
    return (false) ;
  if (Id == CM_SYNTAXHIGHLIGHT || Id == CM_BOOKMARKMARGIN)
    return (true) ;                                 // settings: they apply to every file, with or without one open
  if (e == NULL)
    return (false) ;
  if (e->IsReadOnly () && EditCmdChanges (Id))
    return (false) ;
  if (info->NeedsSelection && !HasSelection (e))
    return (false) ;
  switch (Id)
  {
    case CM_COMMENTTOGGLE :
    case CM_UNCOMMENT :
         return (EditCommentToken (e) != "") ;
    case CM_COMMENTBLOCK :
         return (HasBlockComments (e) && e->Send (SCI_SELECTIONISRECTANGLE) == 0) ;
    case CM_TOGGLEFOLD :
    case CM_FOLDLEVEL1 :
    case CM_FOLDLEVEL2 :
    case CM_FOLDLEVEL3 :
         return (e->GetDisplay ().FoldMargin) ;
    case CM_INSERTFILENAME :
    case CM_INSERTFILEPATH :
         return (e->m_Tag.LongName [0] != '\0') ;
    case CM_CLEARMARKS :
         return (EditMarkCount (e) > 0) ;
  }
  return (true) ;
}

static void ApplyToAll (void)
{
  for (int i = 0 ; i < EditorCount ; i++)
  {
    Editors [i]->EnableColorSyntax (EditConfig.SyntaxHighlighting) ;
    Editors [i]->EnableLeftMargin (EditConfig.LeftMarginVisible) ;
  }
}

bool EditCmdRun (CScintilla *e, WORD Id)
{
  const EditCmdInfo *info = Info (Id) ;

  // the view settings first: they need no editor
  if (Id == CM_SYNTAXHIGHLIGHT || Id == CM_BOOKMARKMARGIN)
  {
    if (Editor != NULL)
      Editor->GetConfigFromInstance (&EditConfig) ;
    if (Id == CM_SYNTAXHIGHLIGHT)
      EditConfig.SyntaxHighlighting = !EditConfig.SyntaxHighlighting ;
    else
      EditConfig.LeftMarginVisible = !EditConfig.LeftMarginVisible ;
    ApplyToAll () ;
    EditCmdUpdateMenu () ;
    return (true) ;
  }
  if (e == NULL || info == NULL)
    return (false) ;
  if (e->IsReadOnly () && EditCmdChanges (Id))
  {
    EditSayReadOnly () ;
    return (false) ;
  }

  // a menu item of a command-table row that runs Scintilla or a local action: the row decides what happens
  int row = EditCmdMenuRow (Id) ;
  if (row >= 0)
  {
    const EditCommand &c = EditCommands [row] ;
    if (c.Post >= ID_FIRSTLOCAL)
      e->LocalKeyAction (c.Post) ;
    else if (c.Sci != 0)
      e->Send (c.Sci) ;
    return (true) ;
  }

  switch (Id)
  {
    case CM_LINEJOIN :         return (JoinLines (e)) ;
    case CM_LINEBLANKBELOW :   return (BlankLineBelow (e)) ;
    case CM_LINESORTASC :      return (SortLines (e, false)) ;
    case CM_LINESORTDESC :     return (SortLines (e, true)) ;
    case CM_LINEDEDUP :        return (RemoveDuplicateLines (e)) ;
    case CM_LINEREMOVEBLANK :  return (RemoveBlankLines (e)) ;
    case CM_LINETRIMTRAILING : return (TrimTrailing (e)) ;
    case CM_TITLECASE :        return (ConvertSelections (e, true)) ;
    case CM_INVERTCASE :       return (ConvertSelections (e, false)) ;
    case CM_COMMENTTOGGLE :    return (ToggleLineComment (e)) ;
    case CM_COMMENTBLOCK :     return (BlockComment (e)) ;
    case CM_UNCOMMENT :        return (Uncomment (e)) ;
    case CM_SELECTWORD :       return (SelectWord (e)) ;
    case CM_SELECTTOBRACE :    return (SelectToBrace (e)) ;
    case CM_SELECTBLOCK :      return (SelectBlock (e)) ;
    case CM_MARKALL :
         {
           int n = EditMarkAll (e) ;
           std::string s = n == 0 ? std::string ("Nothing to mark: select a word first") : "Marked " + std::to_string (n) + " occurrence(s); Search > Clear Marks removes them" ;
           PutStatusMessage (s.c_str ()) ;
           return (n > 0) ;
         }
    case CM_CLEARMARKS :
         ClearMarks (e) ;
         return (true) ;
    case CM_TOGGLEFOLD :       return (ToggleFold (e)) ;
    case CM_FOLDLEVEL1 :       return (FoldLevel (e, 1)) ;
    case CM_FOLDLEVEL2 :       return (FoldLevel (e, 2)) ;
    case CM_FOLDLEVEL3 :       return (FoldLevel (e, 3)) ;
    case CM_INSERTDATETIME :
         {
           SYSTEMTIME t ;
           GetLocalTime (&t) ;
           return (InsertText (e, EditDateTimeText (t))) ;
         }
    case CM_INSERTFILENAME :
         if (e->m_Tag.LongName [0] == '\0')
           return (Refuse ("The file has no name yet")) ;
         return (InsertText (e, ToDoc (e, GetBaseName (e->m_Tag.LongName).c_str ()))) ;
    case CM_INSERTFILEPATH :
         if (e->m_Tag.LongName [0] == '\0')
           return (Refuse ("The file has no name yet")) ;
         return (InsertText (e, ToDoc (e, e->m_Tag.LongName))) ;
    case CM_EOLCRLF :          return (ConvertEols (e, SC_EOL_CRLF)) ;
    case CM_EOLLF :            return (ConvertEols (e, SC_EOL_LF)) ;
  }
  return (false) ;
}

bool EditCmdHandle (WORD Id)
{
  if (Id < CM_FIRSTEDITCMD || Id > CM_LASTEDITCMD)
    return (false) ;
  EditCmdRun (Editor, Id) ;
  return (true) ;
}

void EditCmdUpdateMenu (void)
{
  for (WORD id = CM_FIRSTEDITCMD ; id <= CM_LASTEDITCMD ; id++)
    EnableMenuItem (id, EditCmdEnabled (Editor, id)) ;
  int eol = Editor != NULL ? (int) Editor->Send (SCI_GETEOLMODE) : -1 ;
  CheckMenuItem (CM_EOLCRLF, eol == SC_EOL_CRLF) ;
  CheckMenuItem (CM_EOLLF, eol == SC_EOL_LF) ;
  CheckMenuItem (CM_SYNTAXHIGHLIGHT, Editor != NULL ? Editor->IsColorSyntaxEnabled () : EditConfig.SyntaxHighlighting) ;
  CheckMenuItem (CM_BOOKMARKMARGIN, Editor != NULL ? Editor->IsLeftMarginEnabled () : EditConfig.LeftMarginVisible) ;
}

void EditCmdMenuShortcuts (void)
{
  for (WORD id = CM_FIRSTEDITCMD ; id <= CM_LASTEDITCMD ; id++)
    SetMenuShortcut (id, id) ;
}
