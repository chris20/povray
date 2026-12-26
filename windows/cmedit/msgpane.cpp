//******************************************************************************
///
/// @file windows/cmedit/msgpane.cpp
///
/// The message pane: a read-only Scintilla view of the host's messages. The
/// host keeps the container window (the old message window) and hands the
/// lines over through the functions in msgpane.h; this module owns the
/// Scintilla window inside the container, converts the text to UTF-8, styles
/// each line by its kind, folds as the host says and appends in batches.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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

#include <windows.h>
#include <commctrl.h>
#include <math.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include "Scintilla.h"
#include "msgpane.h"
#include "..\pvdpi.h"
#include "..\pvunderlaygui.h"

// the editor's small-pane state (editorinterface.cpp): Esc in the pane closes the small pane as Esc in an editor does
extern bool             MessagePaneVisible ;
void                    ShowMessagePane (void) ;
void                    SaveMessagePaneZoom (int Zoom) ;   // msgoptions.cpp: [Messages] Zoom, when it differs
void                    MessagePaneLinesChanged (void) ;  // editorinterface.cpp: the pane's least height follows
extern "C" void         SetTabFocus (void) ;

// How the document is kept. Every complete line ends with a line end, so the document always ends in one more line
// that belongs to no record: the open line, empty when there is none. New lines are inserted at the start of the line
// they go in front of (that last line, for an append). Scintilla then gives the new lines new per-line data (fold
// level, markers, fold state) and the data of every existing line stays with its line; see Records. A line with text
// starts with its indent, Indent spaces per level, in its kind's own style; the text after it is in the kind's style
// or, for a strong line, in the kind's header variant. A divider's line holds its hidden dashes and no indent.

namespace
{

const int               MarkerDivider = 0 ;         // draws nothing: it marks the lines the pane draws a rule on
const int               MarginFold = 2 ;
const int               LeftMargin = 4 ;            // pixels at 96 DPI
const int               FoldMarginWidth = 14 ;      // pixels at 96 DPI, as the editor's
const int               RightMargin = 1 ;           // pixels at 96 DPI: Scintilla's own when there is no column limit
const int               MaxLevel = 100 ;
const DWORD             FlushInterval = 50 ;        // milliseconds between writes to Scintilla
const DWORD             SettleInterval = 100 ;      // milliseconds between looks at the end while wrapping settles
const int               SettleQuiet = 3 ;           // looks in a row with the end where it was: wrapping is done
const DWORD             SettleLimit = 10000 ;       // milliseconds after which the looking stops in any case
const size_t            None = (size_t) -1 ;

// Styles: each kind's own, and from StrongBase on the header variant of each kind; then the dashes of a divider, which
// are not shown (they take no width, so the line never wraps, and the rule is the marker's); then the parts of a line
// from mppValue on, and their variants in a strong line
const int               StrongBase = mpkCount ;
const int               DividerStyle = StrongBase + mpkCount ;
const int               PartBase = DividerStyle + 1 ;
const int               StrongPartBase = PartBase + mppCount - 1 ;

static_assert (StrongPartBase + mppCount - 1 <= STYLE_DEFAULT, "the pane's styles must lie below Scintilla's predefined ones") ;

// a stretch of text and what it is shown as (a style, or a part): its length in bytes of UTF-8
typedef std::vector<std::pair<size_t, int> > Stretches ;

// What the pane knows of each complete line, in document order: Records [i] is line i once the queue is written.
struct Record
{
  unsigned              Serial ;                    // the low half of the line's id
  unsigned              Origin ;                    // the high half: its position when it was added
  unsigned short        Tag ;
  unsigned char         Kind ;
  unsigned char         Level ;
  bool                  Header ;
  bool                  Expanded ;
  bool                  Visible ;                   // every header above it is open
  bool                  Strong ;
  bool                  HasText ;                   // not empty: shown indented by its level
  bool                  HasReference ;
  // not yet in the document
  bool                  Fresh ;                     // inserted by the queue: its per-line data is still to be set
  bool                  NeedData ;                  // fold level, markers and fold state to be (re)set
  bool                  NeedVisible ;               // its visibility to be set
  bool                  NeedText ;                  // its new text is in Replacements
} ;

// lines not yet written: inserted in front of document line At, in the order they were added
struct QueuedInsert
{
  size_t                At ;
  size_t                Count ;
  std::string           Text ;                      // UTF-8 and indented, each line followed by "\r\n"
  Stretches             Styles ;                    // length and style of each run: indents, text, line ends
} ;

struct Replacement
{
  int                   Kind ;
  std::string           Text ;                      // UTF-8
  Stretches             Parts ;                     // length and part of each stretch of Text, all of it
} ;

struct CacheEntry
{
  size_t                Index ;
  unsigned              Removed ;                   // the value of Removed when Index was right
} ;

HWND                    Container ;
HWND                    Sci ;
WNDPROC                 OldSciProc ;
SciFnDirect             Fn ;
sptr_t                  Ptr ;
int                     Dpi = 96 ;
MessagePaneHandlers     Handlers ;

std::deque<Record>      Records ;
std::vector<QueuedInsert> Inserts ;
std::unordered_map<unsigned, Replacement> Replacements ;
std::unordered_map<unsigned, MessagePaneReference> References ;
std::unordered_map<unsigned, CacheEntry> Cache ;    // where lines that are there were last found by id
size_t                  DirtyFrom = None ;          // no record before this one needs writing
unsigned                NextSerial = 1 ;
unsigned                Removed ;                   // lines removed from the document since the start (modulo 2^32)
size_t                  MaxLines = MessagePaneDefaultMaxLines ;
bool                    TrimDue ;                   // the cap was lowered below the lines there are
MessagePaneId           Keep ;
size_t                  LastTop = None ;            // the last record of level 0
int                     Indent = MessagePaneDefaultIndent ;     // spaces per level in the document
int                     WantIndent = MessagePaneDefaultIndent ; // spaces per level asked for, in place at the next write
bool                    WrapOn = true ;             // long lines wrap
int                     WrapColumns ;               // at this column, if the window is wider; 0: at the window's edge
COLORREF                RuleColour ;                // the dividers' rule
int                     RuleThickness = 1 ;         // pixels at 96 DPI

// The rules while the host shows a picture under the text (msgpane.h): the host's backdrop function, which the pane's
// own stands in front of, and what that function draws the rules from. Scintilla's function may not call Scintilla, so
// all of it is taken from Scintilla before each paint. Scintilla tells the function which document line it is
// drawing, so a rule is in its divider's line however the lines lie when they are drawn (Scintilla wraps lines as it
// paints); only where the full part ends depends on what was in view before the paint.
struct RuleMeasure
{
  int                   Left ;                      // the text's left edge
  int                   End ;                       // where the rules' full part ends
  int                   Fade ;                      // the pixels they fade over
  int                   Thickness ;                 // pixels
  COLORREF              Colour ;
  std::vector<sptr_t>   Lines ;                     // the document lines that are dividers, ascending

  RuleMeasure () : Left (0), End (0), Fade (0), Thickness (0), Colour (0) {}

  // whether a rule drawn from this is drawn as from Other
  bool SameShape (const RuleMeasure &other) const
  {
    return (Left == other.Left && End == other.End && Fade == other.Fade && Thickness == other.Thickness && Colour == other.Colour) ;
  }
} ;

SciFnBackdrop           HostBackdrop ;              // NULL: none, and the rules are drawn across the pane (DrawRules)
sptr_t                  HostBackdropPtr ;
RuleMeasure             Rules ;

// the open line: the unfinished last line, shown in the document's last line
bool                    OpenActive ;
bool                    OpenShown ;                 // the last line holds text now
bool                    OpenChanged ;               // the document does not show its current state
MessagePaneKind         OpenKind = mpkNormal ;
int                     OpenLevel ;
std::string             OpenText ;

int                     BatchDepth ;
DWORD                   LastFlush ;
UINT_PTR                FlushTimer ;
UINT_PTR                SettleTimer ;               // looks at the end while Scintilla wraps after a resize or zoom
DWORD                   SettleStart ;
sptr_t                  SettleEnd ;                 // the end's display line at the last look
int                     SettleCount ;               // looks in a row that found it there
bool                    Following = true ;          // the view keeps the end in sight until the user scrolls away
bool                    InUserInput ;               // the Scintilla window is handling the user's input
bool                    SwallowChar ;               // the host made the last key a command: drop its WM_CHAR
bool                    SearchRefused ;             // the last search's regular expression was refused (C++ <regex>)
std::wstring            Wide ;                      // conversion buffer

sptr_t Call (unsigned int message, uptr_t wParam = 0, sptr_t lParam = 0)
{
  return (Fn (Ptr, message, wParam, lParam)) ;
}

COLORREF Blend (COLORREF a, COLORREF b, int Percent)
{
  return (RGB (GetRValue (a) + (GetRValue (b) - GetRValue (a)) * Percent / 100,
               GetGValue (a) + (GetGValue (b) - GetGValue (a)) * Percent / 100,
               GetBValue (a) + (GetBValue (b) - GetBValue (a)) * Percent / 100)) ;
}

bool IsDark (COLORREF c)
{
  return ((GetRValue (c) * 299 + GetGValue (c) * 587 + GetBValue (c) * 114) / 1000 < 128) ;
}

sptr_t Opaque (COLORREF c)
{
  return ((sptr_t) (c & 0xffffff) | ((sptr_t) 0xff << 24)) ;
}

int StyleOf (int kind, bool strong)
{
  return (strong ? StrongBase + kind : kind) ;
}

// the style of a part of a line's text; plain text, and a part the pane does not know, have the style of the kind
int PartStyle (int kind, bool strong, int part)
{
  if (part <= mppPlain || part >= mppCount)
    return (StyleOf (kind, strong)) ;
  return ((strong ? StrongPartBase : PartBase) + part - 1) ;
}

// one more stretch; an empty one is left out, and one like the stretch before it is part of that
void AddStretch (Stretches &stretches, size_t length, int what)
{
  if (length == 0)
    return ;
  if (!stretches.empty () && stretches.back ().second == what)
    stretches.back ().first += length ;
  else
    stretches.push_back (std::make_pair (length, what)) ;
}

// the spaces in front of a line's text in the document
size_t PadOf (const Record &r)
{
  return (r.HasText ? (size_t) r.Level * Indent : 0) ;
}

// a weight as Scintilla takes it, or 0 for none given
int ValidWeight (int weight)
{
  return (weight >= 100 && weight <= 900 ? weight : 0) ;
}

// the host's text is in the system ANSI code page; bytes that do not convert become the code page's default
// character rather than stopping the append. Line ends inside a line would split it, so they become blanks.
void AppendUtf8 (std::string &out, const char *s, size_t n)
{
  size_t i ;

  for (i = 0 ; i < n ; i++)
    if ((unsigned char) s [i] >= 0x80)
      break ;
  if (i == n)
  {
    size_t start = out.size () ;
    out.append (s, n) ;
    for (i = start ; i < out.size () ; i++)
      if (out [i] == '\r' || out [i] == '\n')
        out [i] = ' ' ;
    return ;
  }
  int wn = MultiByteToWideChar (CP_ACP, 0, s, (int) n, NULL, 0) ;
  if (wn > 0)
  {
    Wide.resize (wn) ;
    MultiByteToWideChar (CP_ACP, 0, s, (int) n, &Wide [0], wn) ;
    for (i = 0 ; i < Wide.size () ; i++)
      if (Wide [i] == L'\r' || Wide [i] == L'\n')
        Wide [i] = L' ' ;
    int un = WideCharToMultiByte (CP_UTF8, 0, Wide.data (), wn, NULL, 0, NULL, NULL) ;
    if (un > 0)
    {
      size_t start = out.size () ;
      out.resize (start + un) ;
      WideCharToMultiByte (CP_UTF8, 0, Wide.data (), wn, &out [start], un, NULL, NULL) ;
      return ;
    }
  }
  // the conversion failed as a whole: keep the ASCII and mark the rest
  for (i = 0 ; i < n ; i++)
    out += (unsigned char) s [i] < 0x80 && s [i] != '\r' && s [i] != '\n' ? s [i] : '?' ;
}

// The host's text appended to Out as UTF-8, and to Parts the part of every stretch of what was appended: the host's
// runs, each converted by itself (a run does not end inside a character), and what lies beyond them as plain. Runs
// that go on beyond the text end with it.
void AppendParts (std::string &out, Stretches &parts, const char *s, size_t n, const MessagePaneRun *runs, size_t runCount)
{
  size_t at = 0 ;

  for (size_t i = 0 ; runs != NULL && i < runCount && at < n ; i++)
  {
    size_t length = runs [i].Length < n - at ? runs [i].Length : n - at ;
    size_t before = out.size () ;
    AppendUtf8 (out, s + at, length) ;
    AddStretch (parts, out.size () - before, runs [i].Part > mppPlain && runs [i].Part < mppCount ? runs [i].Part : mppPlain) ;
    at += length ;
  }
  size_t before = out.size () ;
  AppendUtf8 (out, s + at, n - at) ;
  AddStretch (parts, out.size () - before, mppPlain) ;
}

bool SmallPaneShown (void)
{
  HWND tabs = Container != NULL ? GetParent (Container) : NULL ;

  return (tabs != NULL && MessagePaneVisible && TabCtrl_GetCurSel (tabs) > 0) ;
}

//------------------------------------------------------------------------------------------------------------------------
// records and ids

// The high half of an id is the line's position when it was added, counted from the first line the pane ever had,
// the low half a serial number. Lines inserted or removed before it since then move it by a few lines at most in
// practice, so it is looked for around where it should be.
MessagePaneId IdOf (size_t index)
{
  return (((MessagePaneId) Records [index].Origin << 32) | Records [index].Serial) ;
}

size_t Find (MessagePaneId id)
{
  unsigned  serial = (unsigned) id ;
  size_t    n = Records.size () ;
  size_t    guess ;

  if (serial == 0 || n == 0)
    return (None) ;
  std::unordered_map<unsigned, CacheEntry>::iterator it = Cache.find (serial) ;
  if (it != Cache.end ())
  {
    unsigned shift = Removed - it->second.Removed ;
    guess = it->second.Index >= shift ? it->second.Index - shift : 0 ;
  }
  else
  {
    unsigned position = (unsigned) (id >> 32) - Removed ;
    guess = position < n ? position : n - 1 ;
  }
  if (guess >= n)
    guess = n - 1 ;
  size_t found = None ;
  for (size_t d = 0 ; d < n ; d++)
  {
    if (guess + d < n && Records [guess + d].Serial == serial)
    {
      found = guess + d ;
      break ;
    }
    if (d > 0 && d <= guess && Records [guess - d].Serial == serial)
    {
      found = guess - d ;
      break ;
    }
    if (guess + d >= n && d > guess)
      break ;
  }
  // only lines that are there are kept: an entry goes when its line does (Forget)
  if (found != None)
  {
    CacheEntry entry = { found, Removed } ;
    Cache [serial] = entry ;
  }
  return (found) ;
}

int FoldLevel (const Record &r)
{
  return ((SC_FOLDLEVELBASE + r.Level) | (r.Header ? SC_FOLDLEVELHEADERFLAG : 0)) ;
}

void MarkDirty (size_t index)
{
  if (DirtyFrom == None || index < DirtyFrom)
    DirtyFrom = index ;
}

// whether a new line of this level put in front of record `at` is shown: as its sibling above it, or by its parent
bool VisibleAt (size_t at, int level)
{
  if (level == 0)
    return (true) ;
  for (size_t i = at ; i-- > 0 ; )
  {
    const Record &r = Records [i] ;
    if (r.Level == level)
      return (r.Visible) ;
    if (r.Level < level)
      return (r.Visible && (!r.Header || r.Expanded)) ;
  }
  return (true) ;
}

// the records of a header's block after its state changed: which of its lines are shown
void UpdateVisibility (size_t header)
{
  struct Open
  {
    int   Level ;
    bool  ChildrenVisible ;
  } ;
  std::vector<Open>     open ;
  const Record          &h = Records [header] ;
  bool                  visible = h.Visible && h.Expanded ;
  int                   base = h.Level ;

  for (size_t i = header + 1 ; i < Records.size () && Records [i].Level > base ; i++)
  {
    Record &r = Records [i] ;
    while (!open.empty () && open.back ().Level >= r.Level)
      open.pop_back () ;
    bool v = open.empty () ? visible : open.back ().ChildrenVisible ;
    if (r.Visible != v)
    {
      r.Visible = v ;
      r.NeedVisible = true ;
      MarkDirty (i) ;
    }
    if (r.Header)
    {
      Open o = { r.Level, v && r.Expanded } ;
      open.push_back (o) ;
    }
  }
}

size_t BlockEnd (size_t header)
{
  size_t i = header + 1 ;
  while (i < Records.size () && Records [i].Level > Records [header].Level)
    i++ ;
  return (i) ;
}

void KillFlushTimer (void)
{
  if (FlushTimer != 0)
    KillTimer (NULL, FlushTimer) ;
  FlushTimer = 0 ;
}

void Schedule (void) ;
void Settle (void) ;

// a new record in front of record `at`, its text queued
MessagePaneId Insert (size_t at, const MessagePaneLine *line, const char *text, size_t length)
{
  MessagePaneKind kind = line != NULL ? line->Kind : mpkNormal ;
  int             level = line != NULL ? line->Level : 0 ;
  Record          r ;

  if (kind < mpkNormal || kind >= mpkCount)
    kind = mpkNormal ;
  if (level < 0)
    level = 0 ;
  if (level > MaxLevel)
    level = MaxLevel ;
  memset (&r, 0, sizeof (r)) ;
  r.Serial = NextSerial++ ;
  r.Origin = (unsigned) (at + Removed) ;
  if (NextSerial == 0)
    NextSerial = 1 ;
  r.Kind = (unsigned char) kind ;
  r.Level = (unsigned char) level ;
  r.Tag = (unsigned short) (line != NULL ? line->Tag : 0) ;
  r.Header = line != NULL && line->Header ;
  r.Expanded = r.Header ? line->Expanded : true ;
  r.Strong = line != NULL && line->Strong ;
  r.HasText = kind != mpkDivider && text != NULL && length > 0 ;
  r.Visible = VisibleAt (at, level) ;
  r.Fresh = true ;
  r.NeedData = true ;
  r.NeedVisible = !r.Visible ;
  if (line != NULL && line->File != NULL && line->File [0] != '\0')
  {
    MessagePaneReference &ref = References [r.Serial] ;
    ref.File = line->File ;
    ref.Line = line->FileLine ;
    ref.Column = line->FileColumn ;
    r.HasReference = true ;
  }

  // the text joins the queued insert it follows directly, if any
  if (Inserts.empty () || Inserts.back ().At + Inserts.back ().Count != at)
  {
    Inserts.push_back (QueuedInsert ()) ;
    Inserts.back ().At = at ;
    Inserts.back ().Count = 0 ;
  }
  QueuedInsert &q = Inserts.back () ;
  size_t pad = PadOf (r) ;
  if (pad > 0)
  {
    q.Text.append (pad, ' ') ;
    q.Styles.push_back (std::make_pair (pad, (int) kind)) ;
  }
  if (kind == mpkDivider)
  {
    q.Text.append (MessagePaneDividerLength, '-') ;
    q.Styles.push_back (std::make_pair ((size_t) MessagePaneDividerLength, DividerStyle)) ;
  }
  if (r.HasText)
  {
    Stretches parts ;
    AppendParts (q.Text, parts, text, length, line != NULL ? line->Runs : NULL, line != NULL ? line->RunCount : 0) ;
    for (size_t i = 0 ; i < parts.size () ; i++)
      AddStretch (q.Styles, parts [i].first, PartStyle (kind, r.Strong, parts [i].second)) ;
  }
  q.Text += "\r\n" ;
  AddStretch (q.Styles, 2, StyleOf (kind, r.Strong)) ;
  q.Count++ ;

  if (LastTop != None && at <= LastTop)
    LastTop++ ;
  if (level == 0 && (LastTop == None || at > LastTop))
    LastTop = at ;
  Records.insert (Records.begin () + at, r) ;
  MarkDirty (at) ;
  MessagePaneId id = IdOf (at) ;
  Schedule () ;
  return (id) ;
}

// forget what belongs to records that are about to go
void Forget (size_t first, size_t count)
{
  for (size_t i = first ; i < first + count ; i++)
  {
    const Record &r = Records [i] ;
    if (r.HasReference)
      References.erase (r.Serial) ;
    if (r.NeedText)
      Replacements.erase (r.Serial) ;
    if (!Cache.empty ())
      Cache.erase (r.Serial) ;
  }
}

// the end of a header's block, quickly for the last top-level one
size_t BlockEndFast (size_t header)
{
  return (header == LastTop ? Records.size () : BlockEnd (header)) ;
}

// What the next trim removes, as indices of today's records: whole top-level blocks and lines in [0, Top); when the
// block of Keep (at KeepAt) is alone over the cap, InBlock lines after its header; and if that is still not enough,
// the top-level blocks and lines after that block in [AfterStart, AfterEnd).
struct TrimPlan
{
  size_t                Top ;
  size_t                KeepAt ;
  size_t                InBlock ;
  size_t                AfterStart ;
  size_t                AfterEnd ;
} ;

TrimPlan PlanTrim (void)
{
  TrimPlan  p = { 0, None, 0, 0, 0 } ;
  size_t    n = Records.size () ;

  if (n <= MaxLines)
    return (p) ;
  size_t keep = Keep != 0 ? Find (Keep) : None ;
  if (keep != None && Records [keep].Level != 0)
    keep = None ;
  while (n - p.Top > MaxLines && p.Top < n && p.Top != keep)
    p.Top = BlockEndFast (p.Top) ;
  if (keep == None || n - p.Top <= MaxLines)
    return (p) ;
  p.KeepAt = keep ;
  size_t end = BlockEndFast (keep) ;
  size_t lines = end - keep - 1 ;
  size_t left = n - p.Top ;
  if (lines + 1 > MaxLines)
  {
    // as many as it takes, and at least a tenth, so that a block that grows is not trimmed at every write
    size_t count = left - MaxLines ;
    if (count < lines / 10)
      count = lines / 10 ;
    if (count > lines)
      count = lines ;
    p.InBlock = count ;
    left -= count ;
  }
  p.AfterStart = p.AfterEnd = end ;
  while (left > MaxLines && p.AfterEnd < n)
  {
    size_t e = BlockEnd (p.AfterEnd) ;
    left -= e - p.AfterEnd ;
    p.AfterEnd = e ;
  }
  return (p) ;
}

// whether the next trim removes record i
bool Doomed (size_t i)
{
  if (Records.size () <= MaxLines)
    return (false) ;
  TrimPlan p = PlanTrim () ;
  return (i < p.Top || (p.KeepAt != None && i > p.KeepAt && i <= p.KeepAt + p.InBlock) || (i >= p.AfterStart && i < p.AfterEnd)) ;
}

//------------------------------------------------------------------------------------------------------------------------
// writing to Scintilla

// the end of the text in display lines: the last line counts only while it holds an open line
sptr_t EndDisplayLine (void)
{
  sptr_t last = Call (SCI_GETLINECOUNT) - 1 ;
  sptr_t end = Call (SCI_VISIBLEFROMDOCLINE, last) ;
  if (Call (SCI_LINELENGTH, last) > 0)
    end += Call (SCI_WRAPCOUNT, last) ;
  return (end) ;
}

// the last line of text is in view (or there is no view to speak of)
bool EndInView (void)
{
  if (Sci == NULL)
    return (true) ;
  sptr_t onScreen = Call (SCI_LINESONSCREEN) ;
  if (onScreen <= 0)
    return (true) ;
  return (Call (SCI_GETFIRSTVISIBLELINE) + onScreen >= EndDisplayLine ()) ;
}

// scroll so that the last line of text is at the bottom; the selection and the caret stay where they are. Returns
// whether it had to scroll.
bool ShowEnd (void)
{
  sptr_t top = EndDisplayLine () - Call (SCI_LINESONSCREEN) ;
  if (top < 0)
    top = 0 ;
  if (Call (SCI_GETFIRSTVISIBLELINE) == top)
    return (false) ;
  Call (SCI_SETFIRSTVISIBLELINE, top) ;
  return (true) ;
}

void SetLastLineText (void)
{
  sptr_t start = Call (SCI_POSITIONFROMLINE, Call (SCI_GETLINECOUNT) - 1) ;
  size_t pad = OpenActive && !OpenText.empty () ? (size_t) OpenLevel * Indent : 0 ;
  std::string text (pad, ' ') ;

  if (OpenActive)
    text += OpenText ;
  Call (SCI_SETTARGETRANGE, start, Call (SCI_GETLENGTH)) ;
  Call (SCI_REPLACETARGET, text.size (), (sptr_t) text.data ()) ;
  if (!text.empty ())
  {
    Call (SCI_STARTSTYLING, start) ;
    Call (SCI_SETSTYLING, text.size (), OpenKind) ;
  }
  OpenShown = !text.empty () ;
}

void WriteInserts (void)
{
  for (size_t i = 0 ; i < Inserts.size () ; i++)
  {
    const QueuedInsert &q = Inserts [i] ;
    sptr_t pos = Call (SCI_POSITIONFROMLINE, q.At) ;
    Call (SCI_SETTARGETRANGE, pos, pos) ;
    Call (SCI_REPLACETARGET, q.Text.size (), (sptr_t) q.Text.data ()) ;
    Call (SCI_STARTSTYLING, pos) ;
    for (size_t j = 0 ; j < q.Styles.size () ; j++)
      Call (SCI_SETSTYLING, q.Styles [j].first, q.Styles [j].second) ;
  }
  Inserts.clear () ;
}

// the line's text, its indent included, in place of what it has; a divider's, its dashes
void ReplaceText (size_t line, const Record &r, const Replacement &rep)
{
  size_t      pad = PadOf (r) ;
  std::string text (pad, ' ') ;

  if (rep.Kind == mpkDivider)
    text.assign (MessagePaneDividerLength, '-') ;
  else
    text += rep.Text ;
  sptr_t start = Call (SCI_POSITIONFROMLINE, line) ;
  Call (SCI_SETTARGETRANGE, start, Call (SCI_GETLINEENDPOSITION, line)) ;
  Call (SCI_REPLACETARGET, text.size (), (sptr_t) text.data ()) ;
  Call (SCI_STARTSTYLING, start) ;
  if (rep.Kind == mpkDivider)
  {
    Call (SCI_SETSTYLING, text.size (), DividerStyle) ;
    return ;
  }
  if (pad > 0)
    Call (SCI_SETSTYLING, pad, rep.Kind) ;
  for (size_t i = 0 ; i < rep.Parts.size () ; i++)
    Call (SCI_SETSTYLING, rep.Parts [i].first, PartStyle (rep.Kind, r.Strong, rep.Parts [i].second)) ;
}

// whether a range of the document touches the hidden dashes of a divider; if so, the divider's line
bool InDivider (sptr_t start, sptr_t end, sptr_t *line)
{
  sptr_t last = Call (SCI_LINEFROMPOSITION, end > start ? end - 1 : end) ;
  for (sptr_t i = Call (SCI_LINEFROMPOSITION, start) ; i <= last ; i++)
  {
    if (i < 0 || (size_t) i >= Records.size () || Records [i].Kind != mpkDivider)
      continue ;
    sptr_t from = Call (SCI_POSITIONFROMLINE, i) ;
    sptr_t to = Call (SCI_GETLINEENDPOSITION, i) ;
    if (end > start ? start < to && end > from : start >= from && start < to)
    {
      *line = i ;
      return (true) ;
    }
  }
  return (false) ;
}

// every line with text gets the indent asked for in place of the one it has; the per-line data stays, as only the
// spaces at the start of each line change
void Reindent (void)
{
  int         from = Indent ;
  std::string spaces ;

  Indent = WantIndent ;
  for (size_t i = 0 ; i < Records.size () ; i++)
  {
    const Record &r = Records [i] ;
    if (!r.HasText || r.Level == 0)
      continue ;
    size_t had = (size_t) r.Level * from ;
    size_t pad = PadOf (r) ;
    sptr_t start = Call (SCI_POSITIONFROMLINE, i) ;
    spaces.assign (pad, ' ') ;
    Call (SCI_SETTARGETRANGE, start, start + had) ;
    Call (SCI_REPLACETARGET, pad, (sptr_t) spaces.data ()) ;
    if (pad > 0)
    {
      Call (SCI_STARTSTYLING, start) ;
      Call (SCI_SETSTYLING, pad, r.Kind) ;
    }
  }
  OpenChanged = OpenChanged || OpenShown ;
}

// per-line data of the records that need it, from DirtyFrom on; shown and hidden lines are set in runs
void WriteLineData (void)
{
  size_t    runStart = None ;
  size_t    runEnd = None ;
  bool      runVisible = false ;

  if (DirtyFrom == None)
    return ;
  for (size_t i = DirtyFrom ; i < Records.size () ; i++)
  {
    Record &r = Records [i] ;
    if (r.NeedText)
    {
      std::unordered_map<unsigned, Replacement>::iterator it = Replacements.find (r.Serial) ;
      if (it != Replacements.end ())
      {
        ReplaceText (i, r, it->second) ;
        Replacements.erase (it) ;
      }
      r.NeedText = false ;
    }
    if (r.NeedData)
    {
      Call (SCI_SETFOLDLEVEL, i, FoldLevel (r)) ;
      if (!r.Fresh)
        Call (SCI_MARKERDELETE, i, -1) ;
      if (r.Kind == mpkDivider)
        Call (SCI_MARKERADD, i, MarkerDivider) ;
      // a new line arrives open; anything else may have been either
      if (!r.Fresh || !r.Expanded)
        Call (SCI_SETFOLDEXPANDED, i, r.Expanded) ;
      r.NeedData = r.Fresh = false ;
    }
    if (r.NeedVisible)
    {
      if (runStart != None && (runEnd != i || runVisible != r.Visible))
      {
        Call (runVisible ? SCI_SHOWLINES : SCI_HIDELINES, runStart, runEnd - 1) ;
        runStart = None ;
      }
      if (runStart == None)
      {
        runStart = i ;
        runVisible = r.Visible ;
      }
      runEnd = i + 1 ;
      r.NeedVisible = false ;
    }
  }
  if (runStart != None)
    Call (runVisible ? SCI_SHOWLINES : SCI_HIDELINES, runStart, runEnd - 1) ;
  DirtyFrom = None ;
}

// remove lines [first, first + count) of the document and their records. The text from the end of the line before
// them to the end of the last one goes, so that the per-line data of the lines around them stays in place; at the top
// there is no line before, and the first line left gets its data again.
void RemoveLines (size_t first, size_t count)
{
  if (count == 0 || first + count > Records.size ())
    return ;
  Forget (first, count) ;
  if (Sci != NULL)
  {
    sptr_t from = first > 0 ? Call (SCI_GETLINEENDPOSITION, first - 1) : 0 ;
    sptr_t to = first > 0 ? Call (SCI_GETLINEENDPOSITION, first + count - 1) : Call (SCI_POSITIONFROMLINE, count) ;
    Call (SCI_DELETERANGE, from, to - from) ;
  }
  Records.erase (Records.begin () + first, Records.begin () + first + count) ;
  Removed += (unsigned) count ;
  if (LastTop != None && LastTop >= first)
  {
    if (LastTop >= first + count)
      LastTop -= count ;
    else
    {
      // it went: the one before is the last level 0 record now
      LastTop = None ;
      for (size_t i = first ; i-- > 0 ; )
      {
        if (Records [i].Level == 0)
        {
          LastTop = i ;
          break ;
        }
      }
    }
  }
  // Scintilla keeps the markers of a removed line by adding them to the line before, and that line takes the
  // visibility of the last line removed
  if (first > 0)
  {
    Records [first - 1].NeedData = true ;
    Records [first - 1].NeedVisible = true ;
    MarkDirty (first - 1) ;
  }
  if (first < Records.size ())
  {
    Records [first].NeedData = true ;
    Records [first].NeedVisible = true ;
    MarkDirty (first) ;
  }
  else if (Sci != NULL && Records.empty ())
  {
    Call (SCI_SETFOLDLEVEL, 0, SC_FOLDLEVELBASE) ;
    Call (SCI_MARKERDELETE, 0, -1) ;
  }
}

// whole top-level blocks and lines from the top, oldest first; the oldest lines of the block in progress when it alone
// is over the cap; and, should that not be enough, what follows that block (see PlanTrim). The last part goes first,
// so that the indices of the plan stay right.
void Trim (void)
{
  if (Records.size () <= MaxLines)
    return ;
  TrimPlan p = PlanTrim () ;
  if (p.AfterEnd > p.AfterStart)
    RemoveLines (p.AfterStart, p.AfterEnd - p.AfterStart) ;
  if (p.InBlock > 0)
  {
    RemoveLines (p.KeepAt + 1, p.InBlock) ;
    // what was under a header that went now belongs to the block's header: show it as that says
    UpdateVisibility (p.KeepAt) ;
  }
  if (p.Top > 0)
    RemoveLines (0, p.Top) ;
}

void FlushNow (void)
{
  KillFlushTimer () ;
  if (Sci == NULL || (Inserts.empty () && DirtyFrom == None && !OpenChanged && WantIndent == Indent && !TrimDue))
    return ;

  bool atEnd = Following || EndInView () ;
  Call (SCI_SETREADONLY, 0) ;
  WriteInserts () ;
  Trim () ;
  TrimDue = false ;
  WriteLineData () ;
  bool reindent = WantIndent != Indent ;
  if (reindent)
    Reindent () ;
  if (OpenChanged)
  {
    SetLastLineText () ;
    OpenChanged = false ;
  }
  Call (SCI_SETREADONLY, 1) ;
  LastFlush = GetTickCount () ;
  if (atEnd)
  {
    Following = true ;
    ShowEnd () ;
    if (reindent)
      Settle () ;
  }
}

VOID CALLBACK FlushTimerProc (HWND, UINT, UINT_PTR, DWORD)
{
  FlushNow () ;
}

void KillSettleTimer (void)
{
  if (SettleTimer != 0)
    KillTimer (NULL, SettleTimer) ;
  SettleTimer = 0 ;
}

// While the view follows the end, look at it every SettleInterval: Scintilla wraps the lines that are not in view
// in the background, and as lines above the view gain or lose display lines it keeps the top line where it is
// without painting, so the end can move out of view with no paint to show it. The looking stops once the end has
// stayed on the same display line for a few looks, when the user scrolls away, or after SettleLimit.
VOID CALLBACK SettleTimerProc (HWND, UINT, UINT_PTR, DWORD)
{
  if (Sci == NULL || !Following || GetTickCount () - SettleStart > SettleLimit)
  {
    KillSettleTimer () ;
    return ;
  }
  sptr_t end = EndDisplayLine () ;
  if (!InUserInput && !EndInView ())
    ShowEnd () ;
  if (end != SettleEnd)
  {
    SettleEnd = end ;
    SettleCount = 0 ;
  }
  else if (++SettleCount >= SettleQuiet)
    KillSettleTimer () ;
}

// the wrapping of the lines changes (the width or the zoom did): keep the end in view while it settles
void Settle (void)
{
  if (Sci == NULL || !Following)
    return ;
  SettleStart = GetTickCount () ;
  SettleEnd = -1 ;
  SettleCount = 0 ;
  if (SettleTimer == 0)
    SettleTimer = SetTimer (NULL, 0, SettleInterval, SettleTimerProc) ;
}

// write now if the last write was long enough ago, else once the interval is up. WM_TIMER comes only when the message
// queue is otherwise empty, so a pending timer does not stop a write that is due (FlushNow cancels the timer).
void Schedule (void)
{
  if (BatchDepth > 0 || Sci == NULL)
    return ;
  DWORD since = GetTickCount () - LastFlush ;
  if (since >= FlushInterval)
    FlushNow () ;
  else if (FlushTimer == 0)
    FlushTimer = SetTimer (NULL, 0, FlushInterval - since, FlushTimerProc) ;
}

void SetFoldState (size_t index, bool expanded)
{
  Record &r = Records [index] ;
  if (!r.Header || r.Expanded == expanded)
    return ;
  r.Expanded = expanded ;
  r.NeedData = true ;
  MarkDirty (index) ;
  UpdateVisibility (index) ;
}

// open the closed headers that hide a line; returns whether there were any
bool OpenAncestors (size_t index)
{
  bool      opened = false ;

  if (index >= Records.size ())
    return (false) ;
  int level = Records [index].Level ;
  for (size_t i = index ; level > 0 && i-- > 0 ; )
  {
    if (Records [i].Level >= level)
      continue ;
    level = Records [i].Level ;
    if (Records [i].Header && !Records [i].Expanded)
    {
      SetFoldState (i, true) ;
      opened = true ;
    }
  }
  return (opened) ;
}

// the visibility of every line from the headers' states, in one pass
void UpdateAllVisibility (void)
{
  struct Open
  {
    int   Level ;
    bool  ChildrenVisible ;
  } ;
  std::vector<Open>     open ;

  for (size_t i = 0 ; i < Records.size () ; i++)
  {
    Record &r = Records [i] ;
    while (!open.empty () && open.back ().Level >= r.Level)
      open.pop_back () ;
    bool v = open.empty () ? true : open.back ().ChildrenVisible ;
    if (r.Visible != v)
    {
      r.Visible = v ;
      r.NeedVisible = true ;
      MarkDirty (i) ;
    }
    if (r.Header)
    {
      Open o = { r.Level, v && r.Expanded } ;
      open.push_back (o) ;
    }
  }
}

// whether the view moved from the display line it had at top: if so, the view follows the end only if it shows it,
// as after the user's own scrolling
void CheckFollowing (sptr_t top)
{
  if (Call (SCI_GETFIRSTVISIBLELINE) == top)
    return ;
  Following = EndInView () ;
  if (!Following)
    KillSettleTimer () ;
}

//------------------------------------------------------------------------------------------------------------------------
// the user

int TextLeft (void)
{
  int left = 0 ;
  for (int m = 0 ; m <= SC_MAX_MARGIN ; m++)
    left += (int) Call (SCI_GETMARGINWIDTHN, m) ;
  return (left) ;
}

// Wrapping at a column: Scintilla wraps at the width of its text area, so the right margin takes what the window has
// beyond WrapColumns columns. The text is not touched. A column is the width of a digit in the default style at the
// zoom in use; with a proportional font that makes a column approximate. Columns count from the text's left edge, so
// a line's indentation counts towards them.
void ApplyWrapWidth (void)
{
  RECT        r ;

  if (Sci == NULL)
    return ;
  int normal = ScaleForDpi (RightMargin, Dpi) ;
  int margin = normal ;
  if (WrapOn && WrapColumns > 0 && GetClientRect (Sci, &r))
  {
    int text = r.right - TextLeft () - (int) Call (SCI_GETMARGINLEFT) ;
    int column = (int) Call (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) "0") ;
    margin = MessagePaneWrapMargin (text, WrapColumns, column, normal) ;
  }
  if (Call (SCI_GETMARGINRIGHT) != margin)
    Call (SCI_SETMARGINRIGHT, 0, margin) ;
}

// the record of the line at a point in the Scintilla window's client area, if there is one there
size_t RecordAt (int x, int y)
{
  if (x < TextLeft ())
    return (None) ;
  sptr_t line = Call (SCI_LINEFROMPOSITION, Call (SCI_POSITIONFROMPOINT, x, y)) ;
  return (line >= 0 && (size_t) line < Records.size () ? (size_t) line : None) ;
}

// a double-click or Ctrl+click on a line with a reference goes there; returns whether it did
bool GoToAt (LPARAM lParam)
{
  if (Handlers.GoTo == NULL)
    return (false) ;
  FlushNow () ;
  size_t index = RecordAt ((short) LOWORD (lParam), (short) HIWORD (lParam)) ;
  if (index == None || !Records [index].HasReference)
    return (false) ;
  std::unordered_map<unsigned, MessagePaneReference>::const_iterator it = References.find (Records [index].Serial) ;
  if (it == References.end ())
    return (false) ;
  MessagePaneReference ref = it->second ;           // the handler may change the pane
  Handlers.GoTo (ref) ;
  return (true) ;
}

// a message by which the user can scroll the view: the scroll bar (also key2scroll), the wheel, keys, and the mouse
// while Scintilla has it captured (dragging a selection past the edge scrolls on mouse moves and on its timer)
bool IsUserScroll (HWND hWnd, UINT message)
{
  switch (message)
  {
    case WM_VSCROLL :
    case WM_MOUSEWHEEL :
    case WM_KEYDOWN :
    case WM_LBUTTONDOWN :
         return (true) ;

    case WM_MOUSEMOVE :
    case WM_TIMER :
         return (GetCapture () == hWnd) ;
  }
  return (false) ;
}

// The rule of every divider on screen, across the middle of its line from the text's left edge to the window's right
// edge (over the right margin that a wrap column makes), the same whatever the horizontal scroll. It is drawn after
// Scintilla has painted, with GDI as Scintilla is (the pane leaves it at its default, GDI and buffered drawing), and
// Scintilla paints whole lines, so a rule it paints over is drawn again at once. The lines are found by their marker,
// which is in the document, rather than by the records, which may hold lines not yet written.
void DrawRules (HDC dc)
{
  RECT        client ;

  if (Sci == NULL || !GetClientRect (Sci, &client))
    return ;
  HDC own = dc == NULL ? GetDC (Sci) : NULL ;
  HDC target = dc != NULL ? dc : own ;
  if (target == NULL)
    return ;
  int left = TextLeft () + (int) Call (SCI_GETMARGINLEFT) ;
  int thickness = ScaleForDpi (RuleThickness, Dpi) ;
  sptr_t lines = Call (SCI_GETLINECOUNT) ;
  sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
  sptr_t bottom = top + Call (SCI_LINESONSCREEN) + 1 ;
  sptr_t last = -1 ;
  HBRUSH brush = NULL ;
  for (sptr_t shown = top ; shown <= bottom ; shown++)
  {
    sptr_t line = Call (SCI_DOCLINEFROMVISIBLE, shown) ;
    if (line >= lines || line == last)
      continue ;
    last = line ;
    if ((Call (SCI_MARKERGET, line) & (1 << MarkerDivider)) == 0 || !Call (SCI_GETLINEVISIBLE, line))
      continue ;
    int y = (int) Call (SCI_POINTYFROMPOSITION, 0, Call (SCI_POSITIONFROMLINE, line)) ;
    int height = (int) Call (SCI_TEXTHEIGHT, line) ;
    RECT r = { left, y + (height - thickness) / 2, client.right, y + (height - thickness) / 2 + thickness } ;
    if (r.bottom <= 0 || r.top >= client.bottom)
      continue ;
    if (brush == NULL)
      brush = CreateSolidBrush (RuleColour) ;
    FillRect (target, &r, brush) ;
  }
  if (brush != NULL)
    DeleteObject (brush) ;
  if (own != NULL)
    ReleaseDC (Sci, own) ;
}

// What the rules are drawn from while the host shows a picture under the text: the dividers' lines, and where the
// rules' full part ends (msgpane.h: where the widest text in view ends, a line that wraps counting as reaching the
// text area's right edge; never less than the fade's own length from the text's left edge). Never called while
// Scintilla paints.
RuleMeasure MeasureRules (void)
{
  RuleMeasure m ;
  RECT        client ;

  m.Thickness = ScaleForDpi (RuleThickness, Dpi) ;
  m.Colour = RuleColour ;
  if (Sci == NULL || !GetClientRect (Sci, &client))
    return (m) ;
  const int mask = 1 << MarkerDivider ;
  int right = client.right - (int) Call (SCI_GETMARGINRIGHT) ;
  int column = (int) Call (SCI_TEXTWIDTH, STYLE_DEFAULT, (sptr_t) "0") ;
  m.Left = TextLeft () + (int) Call (SCI_GETMARGINLEFT) ;
  m.Fade = MessagePaneRuleFadeColumns * (column > 0 ? column : 1) ;
  m.End = m.Left + m.Fade ;
  for (sptr_t line = Call (SCI_MARKERNEXT, 0, mask) ; line >= 0 ; line = Call (SCI_MARKERNEXT, line + 1, mask))
    m.Lines.push_back (line) ;
  sptr_t lines = Call (SCI_GETLINECOUNT) ;
  sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
  // the display lines in view are those of which at least a part is: a line below the window's edge does not count
  int height = (int) Call (SCI_TEXTHEIGHT, 0) ;
  sptr_t bottom = top + (height > 0 ? (client.bottom + height - 1) / height : 1) - 1 ;
  sptr_t last = -1 ;
  for (sptr_t shown = top ; shown <= bottom ; shown++)
  {
    sptr_t line = Call (SCI_DOCLINEFROMVISIBLE, shown) ;
    if (line >= lines || line == last)
      continue ;
    last = line ;
    if (!Call (SCI_GETLINEVISIBLE, line) || (Call (SCI_MARKERGET, line) & mask) != 0)
      continue ;
    sptr_t end = Call (SCI_GETLINEENDPOSITION, line) ;
    if (end == Call (SCI_POSITIONFROMLINE, line))
      continue ;
    int x = Call (SCI_WRAPCOUNT, line) > 1 ? right : (int) Call (SCI_POINTXFROMPOSITION, 0, end) ;
    if (x > m.End)
      m.End = x ;
  }
  if (m.End > right)
    m.End = right ;
  return (m) ;
}

// Before every paint while the host shows a picture under the text, and again after it (Scintilla wraps lines as it
// paints, which can change what is in view): the rules are measured, and when they are to be drawn otherwise than at
// the last paint (the widest text in view is another, the font, the colour), all of the window is painted again with
// the new measure: by the paint of the window that is about to begin, or else by one of its own.
void PrepareRules (void)
{
  RuleMeasure m = MeasureRules () ;

  if (Sci != NULL && !m.SameShape (Rules))
    InvalidateRect (Sci, NULL, FALSE) ;
  Rules = m ;
}

// The rule's colour, Alpha strong, put over one pixel of a backdrop image (red, green, blue, alpha; not
// premultiplied), as one pixel of the same kind: its alpha is that of the two together and its colour the one that
// gives their mix, each rounded to the nearest. Returns whether there is anything of the rule to show.
int RuleOver (unsigned char *p, COLORREF colour, int alpha)
{
  if (alpha <= 0)
    return (0) ;
  int rest = p [3] * (255 - alpha) ;                // what still shows of the picture, of 255 * 255
  int total = alpha * 255 + rest ;
  p [0] = (unsigned char) ((GetRValue (colour) * alpha * 255 + p [0] * rest + total / 2) / total) ;
  p [1] = (unsigned char) ((GetGValue (colour) * alpha * 255 + p [1] * rest + total / 2) / total) ;
  p [2] = (unsigned char) ((GetBValue (colour) * alpha * 255 + p [2] * rest + total / 2) / total) ;
  p [3] = (unsigned char) ((total + 127) / 255) ;
  return (1) ;
}

// The pane's backdrop function, which Scintilla has in place of the host's while the host has set one: the host's
// picture first, then, when the rectangle is the line of a divider, its rule over the picture: across the middle of
// the line, in full as far as the text in view reaches and fading out from there. The rectangle is as wide as the
// text area, so the rule ends where that does. It works from Rules and from what Scintilla hands it: Scintilla calls
// it while it paints, and it may not call Scintilla.
int PaneBackdrop (sptr_t, const struct Sci_Rectangle *rc, Sci_Position line, unsigned char *pixels)
{
  int result = HostBackdrop != NULL ? HostBackdrop (HostBackdropPtr, rc, line, pixels) : 0 ;
  int width = rc->right - rc->left ;
  int height = rc->bottom - rc->top ;
  int thickness = Rules.Thickness < height ? Rules.Thickness : height ;
  int from = Rules.Left > rc->left ? Rules.Left : rc->left ;
  int to = Rules.End + Rules.Fade < rc->right ? Rules.End + Rules.Fade : rc->right ;

  if (line < 0 || width <= 0 || thickness <= 0 || to <= from || !std::binary_search (Rules.Lines.begin (), Rules.Lines.end (), (sptr_t) line))
    return (result) ;
  for (int y = (height - thickness) / 2 ; y < (height - thickness) / 2 + thickness ; y++)
  {
    unsigned char *p = pixels + ((size_t) y * width + (from - rc->left)) * 4 ;
    for (int x = from ; x < to ; x++, p += 4)
      result |= RuleOver (p, Rules.Colour, x < Rules.End ? 255 : MessagePaneRuleAlpha (x - Rules.End + 1, Rules.Fade)) ;
  }
  return (result) ;
}

LRESULT CALLBACK SciWndProc (HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_PAINT :
    case WM_PRINTCLIENT :
    {
      // the render shown under the text measures the rows it holds back (the selections) before Scintilla paints
      povwin::UnderlayPanePaint (hWnd) ;
      // With a picture under the text the dividers' rules are part of the backdrop (PaneBackdrop), measured now for
      // Scintilla's paint and again after it. Without one they are drawn over what Scintilla painted: on the window,
      // or into the DC it was asked to print to.
      if (hWnd == Sci && HostBackdrop != NULL)
        PrepareRules () ;
      LRESULT result = CallWindowProcW (OldSciProc, hWnd, message, wParam, lParam) ;
      if (hWnd == Sci && HostBackdrop != NULL)
        PrepareRules () ;
      else if (hWnd == Sci)
        DrawRules (message == WM_PRINTCLIENT ? (HDC) wParam : NULL) ;
      return (result) ;
    }

    case SCI_SETBACKDROPFUNCTION :
         // The host shows a picture under the pane's text, or no longer does. The pane's own function goes to
         // Scintilla in the host's place and calls the host's; setting or removing a function paints the window again.
         if (hWnd != Sci)
           break ;
         HostBackdrop = (SciFnBackdrop) wParam ;
         HostBackdropPtr = (sptr_t) lParam ;
         return (CallWindowProcW (OldSciProc, hWnd, message, HostBackdrop != NULL ? (WPARAM) (SciFnBackdrop) PaneBackdrop : 0, 0)) ;

    case WM_SYSKEYDOWN :
         SwallowChar = Handlers.Key != NULL && Handlers.Key ((UINT) wParam) ;
         if (SwallowChar)
           return (0) ;
         break ;

    case WM_SYSCHAR :
         if (SwallowChar)
         {
           SwallowChar = false ;
           return (0) ;
         }
         break ;

    case WM_KEYDOWN :
         // the host's key bindings first (Find, Find Next, Zoom ...)
         SwallowChar = Handlers.Key != NULL && Handlers.Key ((UINT) wParam) ;
         if (SwallowChar)
           return (0) ;
         // fall through

    case WM_LBUTTONDOWN :
    case WM_RBUTTONDOWN :
         // keyboard selection, Ctrl+C and the mouse act on all of the text
         if (!Inserts.empty () || DirtyFrom != None || OpenChanged)
           FlushNow () ;
         if (message == WM_LBUTTONDOWN && (wParam & MK_CONTROL) != 0 && GoToAt (lParam))
           return (0) ;
         break ;

    case WM_LBUTTONDBLCLK :
         if (GoToAt (lParam))
           return (0) ;
         break ;

    case WM_CHAR :
         if (SwallowChar)
         {
           SwallowChar = false ;
           return (0) ;
         }
         if (wParam == 0x1b && SmallPaneShown ())
         {
           MessagePaneVisible = false ;
           ShowMessagePane () ;
           SetTabFocus () ;
           return (0) ;
         }
         break ;
  }
  if (!IsUserScroll (hWnd, message) || hWnd != Sci)
    return (CallWindowProcW (OldSciProc, hWnd, message, wParam, lParam)) ;

  // Scintilla reports a scroll (SCN_UPDATEUI) only when it next paints, whoever caused it, so the user's scrolling is
  // recognised here instead: the pane's own scrolling goes through the direct function and never passes this way.
  // Leaving the end stops the following and coming back to it resumes it; a zoom changes neither.
  sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
  sptr_t zoom = Call (SCI_GETZOOM) ;
  InUserInput = true ;
  LRESULT result = CallWindowProcW (OldSciProc, hWnd, message, wParam, lParam) ;
  InUserInput = false ;
  if (Sci != NULL && Call (SCI_GETZOOM) == zoom && Call (SCI_GETFIRSTVISIBLELINE) != top)
  {
    Following = EndInView () ;
    if (!Following)
      KillSettleTimer () ;
  }
  return (result) ;
}

}

//------------------------------------------------------------------------------------------------------------------------

bool MessagePaneCreate (HWND container)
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
  RECT        rect ;

  if (Sci != NULL)
    return (true) ;
  GetClientRect (container, &rect) ;
  Sci = CreateWindowEx (0,
                        "Scintilla",
                        "",
                        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                        0,
                        0,
                        rect.right,
                        rect.bottom,
                        container,
                        NULL,
                        (HINSTANCE) GetWindowLongPtr (container, GWLP_HINSTANCE),
                        NULL) ;
  if (Sci == NULL)
    return (false) ;
  Container = container ;
  Fn = (SciFnDirect) SendMessage (Sci, SCI_GETDIRECTFUNCTION, 0, 0) ;
  Ptr = (sptr_t) SendMessage (Sci, SCI_GETDIRECTPOINTER, 0, 0) ;

  Call (SCI_SETILEXER, 0, 0) ;                      // the pane styles and folds as it appends
  Call (SCI_SETCODEPAGE, SC_CP_UTF8) ;
  Call (SCI_SETMODEVENTMASK, 0) ;
  Call (SCI_SETCOMMANDEVENTS, 0) ;
  Call (SCI_USEPOPUP, SC_POPUP_NEVER) ;             // the container shows the host's menu (WM_CONTEXTMENU)
  Call (SCI_SETUNDOCOLLECTION, 0) ;
  Call (SCI_EMPTYUNDOBUFFER) ;
  Call (SCI_SETEOLMODE, SC_EOL_CRLF) ;              // copied text gets Windows line ends
  Call (SCI_SETWRAPMODE, SC_WRAP_WORD) ;
  Call (SCI_SETWRAPINDENTMODE, SC_WRAPINDENT_SAME) ;   // a wrapped line goes on under its text, past its indent
  Call (SCI_SETHSCROLLBAR, 0) ;
  for (int m = 0 ; m <= SC_MAX_MARGIN ; m++)
    Call (SCI_SETMARGINWIDTHN, m, 0) ;
  Call (SCI_MARKERDEFINE, MarkerDivider, SC_MARK_EMPTY) ;
  Call (SCI_STYLESETVISIBLE, DividerStyle, 0) ;
  // Folding is the pane's own: it sets the levels, opens and closes blocks itself and handles the margin's clicks, so
  // that it knows when the user did it. No automatic folding at all: the only changes to the text are the pane's, and
  // Scintilla would open closed blocks on its own when lines are inserted in front of hidden ones or trimmed.
  Call (SCI_SETMARGINTYPEN, MarginFold, SC_MARGIN_SYMBOL) ;
  Call (SCI_SETMARGINMASKN, MarginFold, SC_MASK_FOLDERS) ;
  Call (SCI_SETMARGINSENSITIVEN, MarginFold, 1) ;
  for (int i = 0 ; i < 7 ; i++)
    Call (SCI_MARKERDEFINE, folders [i] [0], folders [i] [1]) ;
  Call (SCI_SETAUTOMATICFOLD, 0) ;
  Dpi = DpiForWindowOrSystem (Sci) ;
  Call (SCI_SETMARGINLEFT, 0, ScaleForDpi (LeftMargin, Dpi)) ;
  Call (SCI_SETMARGINWIDTHN, MarginFold, ScaleForDpi (FoldMarginWidth, Dpi)) ;
  Call (SCI_SETREADONLY, 1) ;
  OldSciProc = (WNDPROC) SetWindowLongPtrW (Sci, GWLP_WNDPROC, (LONG_PTR) SciWndProc) ;
  povwin::UnderlayPaneOpened (Sci, povwin::upkMessages) ;   // the render under the text, when it is chosen

  // anything said before the window existed
  OpenChanged = OpenActive ;
  FlushNow () ;
  return (true) ;
}

void MessagePaneDestroyed (void)
{
  povwin::UnderlayPaneClosing (Sci) ;               // the host takes its backdrop function away
  HostBackdrop = NULL ;
  HostBackdropPtr = 0 ;
  Rules = RuleMeasure () ;
  KillFlushTimer () ;
  KillSettleTimer () ;
  Sci = NULL ;
  Container = NULL ;
  Fn = NULL ;
  Ptr = 0 ;
  OpenShown = false ;
}

HWND MessagePaneWindow (void)
{
  return (Sci) ;
}

// The height of Lines lines of the pane's text at its font and zoom, with the horizontal scroll bar when the lines do
// not wrap (it may be there): the least height of the pane under an editor is five of them.
int MessagePaneLinesHeight (int lines)
{
  if (Sci == NULL)
    return (lines * ScaleForDpi (16, Dpi)) ;
  int h = lines * (int) Call (SCI_TEXTHEIGHT, 0) ;
  if (!WrapOn)
    h += MulDiv (GetSystemMetrics (SM_CYHSCROLL), Dpi, DpiForWindowOrSystem (NULL)) ;
  return (h) ;
}

void MessagePaneSetHandlers (const MessagePaneHandlers *handlers)
{
  if (handlers != NULL)
    Handlers = *handlers ;
  else
    memset (&Handlers, 0, sizeof (Handlers)) ;
}

void MessagePaneSetStyle (const MessagePaneStyle *style)
{
  if (Sci == NULL || style == NULL)
    return ;

  COLORREF    back = style->Background ;
  COLORREF    text = style->Colours [mpkNormal] ;
  bool        dark = IsDark (back) ;
  bool        atEnd = Following || EndInView () ;
  std::string font ;

  FlushNow () ;
  // Scintilla reads the font name in the document's code page, which is UTF-8
  if (style->FontName != NULL)
    AppendUtf8 (font, style->FontName, strlen (style->FontName)) ;
  Call (SCI_STYLESETFONT, STYLE_DEFAULT, (sptr_t) font.c_str ()) ;
  Call (SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, style->FontSizeCenti * SC_FONT_SIZE_MULTIPLIER / 100) ;
  Call (SCI_STYLESETWEIGHT, STYLE_DEFAULT, style->FontWeight) ;
  Call (SCI_STYLESETFORE, STYLE_DEFAULT, text) ;
  Call (SCI_STYLESETBACK, STYLE_DEFAULT, back) ;
  Call (SCI_STYLECLEARALL) ;
  povwin::UnderlayPaneStyled (Sci, text, back) ;  // the render under the text is limited by their contrast
  for (int k = 0 ; k < mpkCount ; k++)
  {
    int weight = ValidWeight (style->Weights [k]) != 0 ? style->Weights [k] : style->FontWeight ;
    Call (SCI_STYLESETFORE, k, style->Colours [k]) ;
    Call (SCI_STYLESETWEIGHT, k, weight) ;
    // the header variant: its own weight and colour if given, else the kind's
    Call (SCI_STYLESETFORE, StrongBase + k, style->HeaderColourSet ? style->HeaderColour : style->Colours [k]) ;
    Call (SCI_STYLESETWEIGHT, StrongBase + k, ValidWeight (style->HeaderWeight) != 0 ? style->HeaderWeight : weight) ;
  }
  // the parts of a line: each in its own colour, in the weight of normal text or, in a strong line, of strong lines
  int normal = ValidWeight (style->Weights [mpkNormal]) != 0 ? style->Weights [mpkNormal] : style->FontWeight ;
  for (int p = mppPlain + 1 ; p < mppCount ; p++)
  {
    Call (SCI_STYLESETFORE, PartBase + p - 1, style->Parts [p]) ;
    Call (SCI_STYLESETWEIGHT, PartBase + p - 1, normal) ;
    Call (SCI_STYLESETFORE, StrongPartBase + p - 1, style->Parts [p]) ;
    Call (SCI_STYLESETWEIGHT, StrongPartBase + p - 1, ValidWeight (style->HeaderWeight) != 0 ? style->HeaderWeight : normal) ;
  }
  // the dashes of a divider are not shown (SCI_STYLECLEARALL made every style visible). The rule has its kind's colour,
  // blended towards the background, and is twice as thick when the kind's weight (its own or the font's) is bold.
  Call (SCI_STYLESETVISIBLE, DividerStyle, 0) ;
  MessagePaneSetIndent (style->Indent) ;
  RuleColour = Blend (back, style->Colours [mpkDivider], 45) ;
  int ruleWeight = ValidWeight (style->Weights [mpkDivider]) != 0 ? style->Weights [mpkDivider] : style->FontWeight ;
  RuleThickness = ruleWeight >= FW_SEMIBOLD ? 2 : 1 ;
  InvalidateRect (Sci, NULL, FALSE) ;
  Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, Opaque (text)) ;
  // the fold margin and its markers in the editor's way: a faint margin, the boxes between background and text
  COLORREF margin = Blend (back, text, 6) ;
  Call (SCI_SETFOLDMARGINCOLOUR, 1, margin) ;
  Call (SCI_SETFOLDMARGINHICOLOUR, 1, margin) ;
  for (int m = SC_MARKNUM_FOLDEREND ; m <= SC_MARKNUM_FOLDEROPEN ; m++)
  {
    Call (SCI_MARKERSETFORE, m, back) ;
    Call (SCI_MARKERSETBACK, m, Blend (back, text, 55)) ;
  }
  // Scintilla's light-grey selection does not suit a dark background: derive one from the two colours
  if (dark)
  {
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, Opaque (Blend (back, text, 35))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, Opaque (Blend (back, text, 28))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK, Opaque (Blend (back, text, 28))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, Opaque (Blend (back, text, 22))) ;
    Call (SCI_SETELEMENTCOLOUR, SC_ELEMENT_FOLD_LINE, Opaque (Blend (back, text, 45))) ;
  }
  else
  {
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_SECONDARY_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK) ;
    Call (SCI_RESETELEMENTCOLOUR, SC_ELEMENT_FOLD_LINE) ;
  }
  // without wrapping a long line needs the horizontal scroll bar, as wide as the widest line shown so far
  Call (SCI_SETWRAPMODE, style->Wrap ? SC_WRAP_WORD : SC_WRAP_NONE) ;
  Call (SCI_SETHSCROLLBAR, !style->Wrap) ;
  Call (SCI_SETSCROLLWIDTHTRACKING, !style->Wrap) ;
  if (!style->Wrap)
    Call (SCI_SETSCROLLWIDTH, 1) ;
  WrapOn = style->Wrap ;
  if (style->Zoom >= MessagePaneMinZoom && style->Zoom <= MessagePaneMaxZoom && Call (SCI_GETZOOM) != style->Zoom)
    Call (SCI_SETZOOM, style->Zoom) ;
  WrapColumns = style->WrapWidth > 0 && style->WrapWidth <= MessagePaneMaxWrapWidth ? style->WrapWidth : 0 ;
  ApplyWrapWidth () ;
  // the lines wrap again in the new font: keep the end in view while they settle
  if (atEnd)
  {
    Following = true ;
    ShowEnd () ;
    Settle () ;
  }
  MessagePaneLinesChanged () ;                      // a line is taller or shorter in the new font
}

// the lines there are get the new indent at the next write, which is at once if nothing holds it back
void MessagePaneSetIndent (int spaces)
{
  if (spaces < 0 || spaces > MessagePaneMaxIndent)
    spaces = MessagePaneDefaultIndent ;
  if (spaces == WantIndent)
    return ;
  WantIndent = spaces ;
  if (Records.empty () && Inserts.empty () && !OpenActive)
    Indent = spaces ;
  else
    Schedule () ;
}

// 255 (1 - t^2 (3 - 2 t)) with t = d / n and n = Fade + 1 is 255 (n^3 - d^2 (3 n - 2 d)) / n^3: in whole numbers, and
// rounded by adding half of the divisor. A fade longer than any window is, whose cube would not fit, is worked out in
// floating point.
int MessagePaneRuleAlpha (int distance, int fade)
{
  if (distance <= 0)
    return (255) ;
  if (fade <= 0 || distance > fade)
    return (0) ;
  if (fade > 100000)
  {
    double t = distance / (fade + 1.0) ;
    return ((int) floor (255.0 * (1.0 - t * t * (3.0 - 2.0 * t)) + 0.5)) ;
  }
  long long n = (long long) fade + 1 ;
  long long d = distance ;
  long long cube = n * n * n ;
  return ((int) ((2 * 255 * (cube - d * d * (3 * n - 2 * d)) + cube) / (2 * cube))) ;
}

int MessagePaneWrapMargin (int textWidth, int columns, int columnWidth, int normalMargin)
{
  if (columns <= 0 || columnWidth <= 0)
    return (normalMargin) ;
  int beyond = textWidth - columns * columnWidth ;
  return (beyond > normalMargin ? beyond : normalMargin) ;
}

void MessagePaneDpiChanged (int dpi)
{
  if (Sci == NULL || dpi <= 0)
    return ;
  Dpi = dpi ;
  Call (SCI_SETMARGINLEFT, 0, ScaleForDpi (LeftMargin, Dpi)) ;
  Call (SCI_SETMARGINWIDTHN, MarginFold, ScaleForDpi (FoldMarginWidth, Dpi)) ;
  ApplyWrapWidth () ;
  Settle () ;
}

void MessagePaneForward (UINT message, WPARAM wParam, LPARAM lParam)
{
  if (Sci != NULL)
    SendMessage (Sci, message, wParam, lParam) ;
}

void MessagePaneResize (int width, int height)
{
  if (Sci == NULL)
    return ;
  bool atEnd = Following || EndInView () ;
  MoveWindow (Sci, 0, 0, width, height, TRUE) ;
  ApplyWrapWidth () ;
  if (atEnd)
  {
    Following = true ;
    ShowEnd () ;
    Settle () ;
  }
}

void MessagePaneNotify (const NMHDR *header)
{
  if (Sci == NULL || header == NULL || header->hwndFrom != Sci)
    return ;
  switch (header->code)
  {
    case SCN_PAINTED :
         // Scintilla wraps lines as it paints them, so the end found by the last scroll can move further down: while
         // the view follows, every paint checks again. A scroll that changes nothing does not repaint, so this cannot
         // loop.
         if (Following && !InUserInput && !EndInView ())
           ShowEnd () ;
         break ;

    case SCN_ZOOM :
         // the lines wrap again at the new size, while Scintilla is still at the zoom: look at the end from the timer.
         // A column is wider or narrower now. The zoom is kept for the next run, whoever changed it (a key, the
         // wheel with Ctrl, the settings).
         ApplyWrapWidth () ;
         Settle () ;
         SaveMessagePaneZoom ((int) Call (SCI_GETZOOM)) ;
         if (!WrapOn)
           Call (SCI_SETSCROLLWIDTH, 1) ;          // the widest line seen is wider or narrower now
         MessagePaneLinesChanged () ;               // so is a line
         break ;

    case SCN_MARGINCLICK :
    {
      const SCNotification *n = (const SCNotification *) header ;
      if (n->margin != MarginFold)
        break ;
      FlushNow () ;
      sptr_t line = Call (SCI_LINEFROMPOSITION, n->position) ;
      if (line < 0 || (size_t) line >= Records.size () || !Records [line].Header)
        break ;
      bool expanded = !Records [line].Expanded ;
      MessagePaneId id = IdOf (line) ;
      int tag = Records [line].Tag ;
      SetFoldState (line, expanded) ;
      FlushNow () ;
      if (Handlers.UserFold != NULL)
        Handlers.UserFold (id, tag, expanded) ;
      break ;
    }
  }
}

//------------------------------------------------------------------------------------------------------------------------
// lines

MessagePaneId MessagePaneAddLine (const MessagePaneLine *line, const char *text, size_t length)
{
  return (Insert (Records.size (), line, text, length)) ;
}

MessagePaneId MessagePaneInsertLine (MessagePaneId after, const MessagePaneLine *line, const char *text, size_t length)
{
  size_t index = Find (after) ;
  if (index == None)
    return (0) ;
  return (Insert (index + 1, line, text, length)) ;
}

MessagePaneId MessagePaneLastLine (void)
{
  return (Records.empty () ? 0 : IdOf (Records.size () - 1)) ;
}

MessagePaneId MessagePaneLastInBlock (MessagePaneId header)
{
  size_t index = Find (header) ;
  if (index == None)
    return (0) ;
  return (IdOf (BlockEnd (index) - 1)) ;
}

bool MessagePaneExists (MessagePaneId id)
{
  size_t index = Find (id) ;
  return (index != None && !Doomed (index)) ;
}

void MessagePaneReplaceLine (MessagePaneId id, MessagePaneKind kind, const char *text, size_t length,
                             const MessagePaneRun *runs, size_t runCount)
{
  size_t index = Find (id) ;
  if (index == None)
    return ;
  if (kind < mpkNormal || kind >= mpkCount)
    kind = mpkNormal ;
  Record &r = Records [index] ;
  Replacement &rep = Replacements [r.Serial] ;
  rep.Kind = kind ;
  rep.Text.clear () ;
  rep.Parts.clear () ;
  if (kind != mpkDivider && text != NULL)
    AppendParts (rep.Text, rep.Parts, text, length, runs, runCount) ;
  if ((r.Kind == mpkDivider) != (kind == mpkDivider))
    r.NeedData = true ;
  r.Kind = (unsigned char) kind ;
  r.HasText = !rep.Text.empty () ;
  r.NeedText = true ;
  MarkDirty (index) ;
  Schedule () ;
}

void MessagePaneDeleteLine (MessagePaneId id)
{
  size_t index = Find (id) ;
  if (index == None)
    return ;
  // queued lines are placed by line number, and the removal goes to the document at once: write the queue first
  if (Sci != NULL && !Inserts.empty ())
  {
    FlushNow () ;
    if ((index = Find (id)) == None)
      return ;
  }
  else if (Sci == NULL && !Inserts.empty ())
    return ;
  if (Records [index].Header && BlockEnd (index) > index + 1)
    return ;
  if (Sci != NULL)
    Call (SCI_SETREADONLY, 0) ;
  RemoveLines (index, 1) ;
  if (Sci != NULL)
    Call (SCI_SETREADONLY, 1) ;
  Schedule () ;
}

void MessagePaneSetHeader (MessagePaneId id, bool header, bool expanded)
{
  size_t index = Find (id) ;
  if (index == None)
    return ;
  Record &r = Records [index] ;
  if (r.Header == header && (!header || r.Expanded == expanded))
    return ;
  r.Header = header ;
  r.Expanded = header ? expanded : true ;
  r.NeedData = true ;
  MarkDirty (index) ;
  UpdateVisibility (index) ;
  Schedule () ;
}

void MessagePaneSetExpanded (MessagePaneId header, bool expanded)
{
  size_t index = Find (header) ;
  if (index == None)
    return ;
  SetFoldState (index, expanded) ;
  Schedule () ;
}

bool MessagePaneGetExpanded (MessagePaneId header)
{
  size_t index = Find (header) ;
  return (index != None && Records [index].Expanded) ;
}

void MessagePaneSetOpenLine (MessagePaneKind kind, const char *text, size_t length, int level)
{
  OpenActive = true ;
  OpenKind = kind == mpkDivider ? mpkNormal : kind ;
  OpenLevel = level < 0 ? 0 : level > MaxLevel ? MaxLevel : level ;
  OpenText.clear () ;
  if (kind != mpkDivider && text != NULL)
    AppendUtf8 (OpenText, text, length) ;
  OpenChanged = true ;
  Schedule () ;
}

MessagePaneId MessagePaneCloseOpenLine (const MessagePaneLine *line, const char *text, size_t length)
{
  if (OpenActive || OpenShown)
  {
    OpenActive = false ;
    OpenText.clear () ;
    OpenChanged = true ;
  }
  if (line == NULL)
  {
    Schedule () ;
    return (0) ;
  }
  return (MessagePaneAddLine (line, text, length)) ;
}

void MessagePaneClear (void)
{
  KillFlushTimer () ;
  Removed += (unsigned) Records.size () ;
  Records.clear () ;
  Inserts.clear () ;
  Replacements.clear () ;
  References.clear () ;
  Cache.clear () ;
  DirtyFrom = None ;
  LastTop = None ;
  Keep = 0 ;
  Indent = WantIndent ;
  OpenActive = OpenShown = OpenChanged = false ;
  OpenText.clear () ;
  Following = true ;
  if (Sci == NULL)
    return ;
  Call (SCI_SETREADONLY, 0) ;
  Call (SCI_CLEARALL) ;
  Call (SCI_MARKERDELETEALL, -1) ;
  if (!WrapOn)
    Call (SCI_SETSCROLLWIDTH, 1) ;                  // the widest line seen went with the text
  // the one line left keeps the per-line data of the first line there was
  Call (SCI_SETFOLDLEVEL, 0, SC_FOLDLEVELBASE) ;
  Call (SCI_SETFOLDEXPANDED, 0, 1) ;
  Call (SCI_SETREADONLY, 1) ;
}

void MessagePaneSetMaxLines (size_t maxLines)
{
  MaxLines = maxLines < (size_t) MessagePaneMinMaxLines ? MessagePaneMinMaxLines : maxLines ;
  if (Records.size () > MaxLines)
  {
    TrimDue = true ;
    Schedule () ;
  }
}

void MessagePaneSetKeep (MessagePaneId header)
{
  Keep = header ;
}

//------------------------------------------------------------------------------------------------------------------------
// batches

void MessagePaneBeginBatch (void)
{
  BatchDepth++ ;
}

void MessagePaneEndBatch (void)
{
  if (BatchDepth > 0 && --BatchDepth == 0 && (!Inserts.empty () || DirtyFrom != None || OpenChanged))
    Schedule () ;
}

void MessagePaneFlush (void)
{
  FlushNow () ;
}

//------------------------------------------------------------------------------------------------------------------------
// reading

void MessagePaneCopy (bool allIfNoSelection)
{
  if (Sci == NULL)
    return ;
  FlushNow () ;
  if (Call (SCI_GETSELECTIONEMPTY) == 0)
    Call (SCI_COPY) ;
  else if (allIfNoSelection)
    Call (SCI_COPYRANGE, 0, Call (SCI_GETLENGTH)) ;
}

void MessagePaneSelectAll (void)
{
  if (Sci == NULL)
    return ;
  FlushNow () ;
  Call (SCI_SELECTALL) ;
}

bool MessagePaneHasSelection (void)
{
  return (Sci != NULL && Call (SCI_GETSELECTIONEMPTY) == 0) ;
}

bool MessagePaneIsEmpty (void)
{
  return (Records.empty () && !OpenActive) ;
}

bool MessagePaneHasFocus (void)
{
  return (Sci != NULL && GetFocus () == Sci) ;
}

bool MessagePaneSelectedLine (std::string *text)
{
  if (Sci == NULL || text == NULL || Call (SCI_GETSELECTIONEMPTY) != 0)
    return (false) ;
  sptr_t start = Call (SCI_GETSELECTIONSTART) ;
  sptr_t end = Call (SCI_GETSELECTIONEND) ;
  sptr_t line = Call (SCI_LINEFROMPOSITION, start) ;
  if (Call (SCI_LINEFROMPOSITION, end) != line || ((size_t) line < Records.size () && Records [line].Kind == mpkDivider))
    return (false) ;
  std::string utf8 ((size_t) (end - start) + 1, '\0') ;
  Sci_TextRangeFull range = { { start, end }, &utf8 [0] } ;
  Call (SCI_GETTEXTRANGEFULL, 0, (sptr_t) &range) ;
  utf8.resize ((size_t) (end - start)) ;
  int wn = MultiByteToWideChar (CP_UTF8, 0, utf8.data (), (int) utf8.size (), NULL, 0) ;
  if (wn <= 0)
    return (false) ;
  Wide.resize (wn) ;
  MultiByteToWideChar (CP_UTF8, 0, utf8.data (), (int) utf8.size (), &Wide [0], wn) ;
  int an = WideCharToMultiByte (CP_ACP, 0, Wide.data (), wn, NULL, 0, NULL, NULL) ;
  if (an <= 0)
    return (false) ;
  text->resize (an) ;
  WideCharToMultiByte (CP_ACP, 0, Wide.data (), wn, &(*text) [0], an, NULL, NULL) ;
  return (true) ;
}

//------------------------------------------------------------------------------------------------------------------------
// commands

bool MessagePaneSearch (const char *text, int flags, bool reverse)
{
  std::string what ;

  SearchRefused = false ;
  if (Sci == NULL || text == NULL || *text == '\0')
    return (false) ;
  FlushNow () ;
  AppendUtf8 (what, text, strlen (text)) ;
  sptr_t length = Call (SCI_GETLENGTH) ;
  sptr_t from = reverse ? Call (SCI_GETSELECTIONSTART) : Call (SCI_GETSELECTIONEND) ;
  Call (SCI_SETSEARCHFLAGS, flags) ;
  Call (SCI_SETSTATUS, SC_STATUS_OK) ;
  for (int pass = 0 ; pass < 2 ; pass++)            // the second goes on from the other end
  {
    Call (SCI_SETTARGETRANGE, from, reverse ? 0 : length) ;
    while (Call (SCI_SEARCHINTARGET, what.size (), (sptr_t) what.data ()) >= 0)
    {
      sptr_t start = Call (SCI_GETTARGETSTART) ;
      sptr_t end = Call (SCI_GETTARGETEND) ;
      // a divider's hidden dashes are not text to find: go on past its line
      sptr_t divider ;
      if (InDivider (start, end, &divider))
      {
        if (reverse)
          Call (SCI_SETTARGETRANGE, Call (SCI_POSITIONFROMLINE, divider), 0) ;
        else
          Call (SCI_SETTARGETRANGE, Call (SCI_POSITIONFROMLINE, divider + 1), length) ;
        continue ;
      }
      sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
      // the pane folds by itself (no automatic folding): open what hides the lines of the match
      bool opened = false ;
      for (sptr_t line = Call (SCI_LINEFROMPOSITION, start) ; line <= Call (SCI_LINEFROMPOSITION, end) ; line++)
        opened = OpenAncestors ((size_t) line) || opened ;
      if (opened)
        FlushNow () ;
      Call (SCI_SETSEL, start, end) ;
      Call (SCI_SCROLLRANGE, end, start) ;
      CheckFollowing (top) ;
      return (true) ;
    }
    from = reverse ? length : 0 ;
  }
  SearchRefused = Call (SCI_GETSTATUS) == SC_STATUS_WARN_REGEX ;
  Call (SCI_SETSTATUS, SC_STATUS_OK) ;
  return (false) ;
}

bool MessagePaneSearchRefused (void)
{
  return (SearchRefused) ;
}

void MessagePaneFoldAll (bool expanded)
{
  if (Sci == NULL)
    return ;
  FlushNow () ;
  sptr_t top = Call (SCI_GETFIRSTVISIBLELINE) ;
  for (size_t i = 0 ; i < Records.size () ; i++)
  {
    Record &r = Records [i] ;
    if (r.Header && r.Expanded != expanded)
    {
      r.Expanded = expanded ;
      r.NeedData = true ;
      MarkDirty (i) ;
    }
  }
  UpdateAllVisibility () ;
  FlushNow () ;
  // the caret on a line that is now hidden goes to the header that hides it
  sptr_t caret = Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)) ;
  if (!expanded && caret >= 0 && (size_t) caret < Records.size () && !Records [caret].Visible)
  {
    size_t i = (size_t) caret ;
    while (i > 0 && !Records [i].Visible)
      i-- ;
    Call (SCI_SETEMPTYSELECTION, Call (SCI_POSITIONFROMLINE, i)) ;
  }
  if (!Following)
    CheckFollowing (top) ;
}

void MessagePaneZoom (int step)
{
  if (Sci == NULL)
    return ;
  if (step > 0)
    Call (SCI_ZOOMIN) ;
  else if (step < 0)
    Call (SCI_ZOOMOUT) ;
  else
    Call (SCI_SETZOOM, 0) ;
}

bool MessagePaneCaretPoint (POINT *point)
{
  if (Sci == NULL || point == NULL)
    return (false) ;
  sptr_t pos = Call (SCI_GETCURRENTPOS) ;
  point->x = (LONG) Call (SCI_POINTXFROMPOSITION, 0, pos) ;
  point->y = (LONG) (Call (SCI_POINTYFROMPOSITION, 0, pos) + Call (SCI_TEXTHEIGHT, Call (SCI_LINEFROMPOSITION, pos))) ;
  return (ClientToScreen (Sci, point) != FALSE) ;
}

bool MessagePaneGetReference (const POINT *screenPoint, MessagePaneReference *reference)
{
  size_t      index ;

  if (Sci == NULL || reference == NULL)
    return (false) ;
  FlushNow () ;
  if (screenPoint != NULL)
  {
    POINT pt = *screenPoint ;
    ScreenToClient (Sci, &pt) ;
    index = RecordAt (pt.x, pt.y) ;
  }
  else
  {
    sptr_t line = Call (SCI_LINEFROMPOSITION, Call (SCI_GETCURRENTPOS)) ;
    index = line >= 0 && (size_t) line < Records.size () ? (size_t) line : None ;
  }
  if (index == None || !Records [index].HasReference)
    return (false) ;
  std::unordered_map<unsigned, MessagePaneReference>::const_iterator it = References.find (Records [index].Serial) ;
  if (it == References.end ())
    return (false) ;
  *reference = it->second ;
  return (true) ;
}
