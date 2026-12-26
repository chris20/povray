//******************************************************************************
///
/// @file windows/cmedit/msgpane.h
///
/// The message pane: a read-only Scintilla view of the host's messages. The
/// host owns the container window and decides what the lines mean; the pane
/// shows them, folded as the host says.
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

#ifndef MSGPANE_H_INCLUDED
#define MSGPANE_H_INCLUDED

#include <windows.h>
#include <stddef.h>

#include <string>

// Plain functions with C++ linkage in the global namespace, like pvdpi.h, so that the host (namespace povwin) can
// include this without the editor's headers. Text is given in the system ANSI code page; the pane converts it.
// Every function must be called on the thread that created the pane (the UI thread).
//
// The pane knows structure, not messages: every line has a kind (its colour), a fold level (0 = top level; a line
// belongs to the nearest header above it with a lower level), whether it is a header and whether that header is open,
// whether it is shown strong (the header variant of its kind's style), and optionally a reference to a place in a
// file. Lines are added and changed through the functions below; all of it is queued and written to Scintilla in one
// go at the end of a batch or within about 50 ms.
//
// A line with text is shown indented by its level: the pane puts the spaces in front of the text in the document (so
// that a copied selection has them too). The text given to and kept by the host never has them.
//
// A divider is a rule across the middle of its line, which the pane draws over what Scintilla has painted, from the
// text's left edge to the window's right edge whatever the wrap column (while the host shows a picture under the text
// it is shorter and fades out: MessagePaneRuleFadeColumns below). The line holds MessagePaneDividerLength dashes in
// a style that is not shown, so that they take no room and never wrap while a copy of the text still shows a rule. Find passes over them. The host's text for a divider (and what the
// host keeps) is still empty.

// the pane's own kinds of line; the host maps its msgtype values onto these
enum MessagePaneKind
{
  mpkNormal = 0,
  mpkWarning,
  mpkError,
  mpkDebug,
  mpkDivider,                                       // shown as a rule across the pane; its text is ignored (see above)
  mpkCount
} ;

// The parts of a line's text that are shown in a colour of their own. The pane does not know what they mean: the host
// says which stretch of a line's text is which part (its runs), and the style gives every part its colour
// (MessagePaneStyle::Parts). A part is shown in the weight of normal text, in a strong line in that of strong lines.
enum MessagePanePart
{
  mppPlain = 0,                                     // no part: the colour of the line's kind
  mppValue,                                         // a value: a number, a name, a path
  mppOn,                                            // a switch that is on
  mppOff,                                           // a switch that is off
  mppQuiet,                                         // of less weight: a remark, a unit, a time of day
  mppLeader,                                        // the dots that lead from a name to its value
  mppTitle,                                         // the title of a block
  mppGood,                                          // an outcome: it went well
  mppCaution,                                       // an outcome: with warnings, or stopped
  mppBad,                                           // an outcome: it failed
  mppCount
} ;

// One stretch of a line's text and the part it is. A line's runs follow each other from the start of its text; text
// beyond the last run is plain, and so is a run whose part is not one of the above. Lengths are in bytes of the text
// as the host gives it; in a double-byte code page a run must not end inside a character.
struct MessagePaneRun
{
  size_t                Length ;
  MessagePanePart       Part ;
} ;

// A line added by the host. Line numbers shift as the oldest lines are trimmed, so a line is named by the id it got
// when it was added. 0 is no line; the id of a line that has gone is simply not found any more.
typedef unsigned long long MessagePaneId ;

struct MessagePaneLine
{
  MessagePaneKind       Kind ;
  int                   Level ;                     // 0 = top level
  bool                  Header ;                    // the lines after it with a higher level are its block
  bool                  Expanded ;                  // a header's state when it arrives
  bool                  Strong ;                    // shown in the header variant of its kind's style
  const char            *File ;                     // a reference: the full path, or NULL for none
  int                   FileLine ;                  // 0: not known
  int                   FileColumn ;                // 0: not known
  int                   Tag ;                       // the host's own, 0-65535; given back with UserFold
  const MessagePaneRun  *Runs ;                     // the parts of its text, or NULL: all of it is plain
  size_t                RunCount ;
} ;

struct MessagePaneReference
{
  std::string           File ;
  int                   Line ;
  int                   Column ;
} ;

const int MessagePaneDefaultIndent = 2 ;
const int MessagePaneMaxIndent = 8 ;
const int MessagePaneDefaultHeaderWeight = 700 ;

const int MessagePaneMinMaxLines = 1000 ;
const int MessagePaneMaxMaxLines = 5000000 ;
const int MessagePaneDefaultMaxLines = 500000 ;
const int MessagePaneMaxWrapWidth = 1000 ;
const int MessagePaneMinZoom = -10 ;                // the zoom's range, Scintilla's own (as the editors')
const int MessagePaneMaxZoom = 60 ;
const int MessagePaneDividerLength = 80 ;           // the hidden dashes a divider line holds

// The rule of a divider while the pane's Scintilla window has a backdrop function (SCI_SETBACKDROPFUNCTION: the host
// shows a picture under the text). It then crosses neither the pane nor the picture: it is drawn in full from the
// text's left edge to where the widest text in view ends, and from there it fades out over MessagePaneRuleFadeColumns
// columns. Where the text ends: the right end of the text of every line that has a display line in view, a line that
// wraps counting as reaching the text area's right edge; never less than MessagePaneRuleFadeColumns columns from the
// text's left edge. A column is the width of a digit in the default style at the zoom in use. The rule is then part of
// the backdrop: the pane puts a function of its own in front of the host's, which draws the rule over the host's
// picture in the line Scintilla says it is drawing, and Scintilla draws both under the text; so the rule ends where the
// text area does, it is in its own line however the lines wrap, and a paint of any part of the window leaves the rule
// as it is. Where the full part ends is measured before each paint and again after it: when a paint itself changes
// what is in view (Scintilla wraps lines as it paints), the rules get their new length with the paint that follows
// at once. Without a backdrop function the rule crosses the pane to the window's right edge, as described above.
const int MessagePaneRuleFadeColumns = 16 ;

// How strong a fading rule is Distance pixels beyond its full part (the first pixel beyond it is at distance 1) when
// it fades over Fade pixels: 255 for a Distance of 0 or less, 0 beyond Fade, and between them 255 (1 - s) rounded (the
// nearest whole number, halves up), with s = t^2 (3 - 2 t) and t = Distance / (Fade + 1). That is the smooth step the
// render under the text uses on the rows it is held back on (pvunderlay.h): no visible edge where the fade starts or
// where it ends.
int MessagePaneRuleAlpha (int Distance, int Fade) ;

// The right margin that makes the text area at most Columns columns wide (columns of ColumnWidth pixels, counted from
// the text's left edge): what the text area of TextWidth pixels has beyond them, never less than NormalMargin. Columns 0:
// no limit (NormalMargin).
int MessagePaneWrapMargin (int TextWidth, int Columns, int ColumnWidth, int NormalMargin) ;

struct MessagePaneStyle
{
  const char  *FontName ;
  int         FontSizeCenti ;                       // hundredths of a point
  int         FontWeight ;                          // FW_*
  bool        Wrap ;                                // long lines wrap at the window's width
  int         WrapWidth ;                           // with Wrap: at this column if the window is wider; 0: no limit
  COLORREF    Background ;
  COLORREF    Colours [mpkCount] ;                  // text colour per kind (that of mpkDivider is the rule's)
  int         Weights [mpkCount] ;                  // font weight per kind, 100-900; 0: FontWeight
  int         HeaderWeight ;                        // of strong lines, 100-900; 0: as their kind's
  bool        HeaderColourSet ;
  COLORREF    HeaderColour ;                        // of strong lines if HeaderColourSet; else their kind's colour
  int         Indent ;                              // spaces per level, 0 to MessagePaneMaxIndent
  int         Zoom ;                                // points added to the font size, as Scintilla's zoom
  COLORREF    Parts [mppCount] ;                    // text colour per part of a line (that of mppPlain is not used)
} ;

// what the pane asks of the host
struct MessagePaneHandlers
{
  void        (*GoTo) (const MessagePaneReference& Reference) ;     // double-click or Ctrl+click on a line with one
  void        (*UserFold) (MessagePaneId Header, int Tag, bool Expanded) ;   // the user opened or closed a block
  // a key pressed in the pane, before the pane handles it: true if the host made it a command (its WM_CHAR is then
  // dropped too)
  bool        (*Key) (UINT VirtualKey) ;
} ;

bool MessagePaneCreate (HWND Container) ;           // the Scintilla window, a child filling Container
void MessagePaneDestroyed (void) ;                  // Container is going (its WM_DESTROY): forget the windows
HWND MessagePaneWindow (void) ;                     // the Scintilla window, or NULL
int MessagePaneLinesHeight (int Lines) ;            // pixels for so many lines of its text (font, zoom, scroll bar)
void MessagePaneSetHandlers (const MessagePaneHandlers *Handlers) ;
void MessagePaneSetStyle (const MessagePaneStyle *Style) ;   // font, colours, weights and indent, applied at once
void MessagePaneSetIndent (int Spaces) ;            // spaces per level, for the lines there are and those to come
void MessagePaneDpiChanged (int Dpi) ;              // rescale the pixel sizes the pane sets itself
void MessagePaneForward (UINT message, WPARAM wParam, LPARAM lParam) ;   // WM_SETTINGCHANGE, WM_SYSCOLORCHANGE
void MessagePaneResize (int Width, int Height) ;    // Container's WM_SIZE
void MessagePaneNotify (const NMHDR *Header) ;      // Container's WM_NOTIFY from the Scintilla window

// complete lines. A line added under a closed header (or under any closed header above that) arrives hidden.
MessagePaneId MessagePaneAddLine (const MessagePaneLine *Line, const char *Text, size_t Length) ;     // at the end
MessagePaneId MessagePaneInsertLine (MessagePaneId After, const MessagePaneLine *Line, const char *Text, size_t Length) ;
MessagePaneId MessagePaneLastLine (void) ;          // the last complete line, or 0
MessagePaneId MessagePaneLastInBlock (MessagePaneId Header) ;   // the last line of its block (itself if it has none)
// whether the line is there and stays: one that the next trim of history will remove counts as gone already
bool MessagePaneExists (MessagePaneId Id) ;
// in place, keeping the line's level, block, strong state and reference; the new text has the runs given, or none
void MessagePaneReplaceLine (MessagePaneId Id, MessagePaneKind Kind, const char *Text, size_t Length,
                             const MessagePaneRun *Runs = NULL, size_t RunCount = 0) ;
void MessagePaneDeleteLine (MessagePaneId Id) ;     // one line without a block of its own, wherever it is
void MessagePaneSetHeader (MessagePaneId Id, bool Header, bool Expanded) ;    // a line that gains (or loses) a block
void MessagePaneSetExpanded (MessagePaneId Header, bool Expanded) ;
bool MessagePaneGetExpanded (MessagePaneId Header) ;
void MessagePaneClear (void) ;

// the open line: the unfinished last line, shown after the complete lines and updated in place
void MessagePaneSetOpenLine (MessagePaneKind Kind, const char *Text, size_t Length, int Level = 0) ;   // show or update it
// it becomes a complete line at the end; with Line NULL it only goes from the screen (and 0 is returned)
MessagePaneId MessagePaneCloseOpenLine (const MessagePaneLine *Line, const char *Text, size_t Length) ;

// History: when there are more lines than the cap, whole top-level blocks and lines go from the top, oldest first,
// never the block of Keep; if that block alone is over the cap, the oldest lines under its header go, as many as it
// takes and at least a tenth of them. After every write the pane is within the cap.
void MessagePaneSetMaxLines (size_t MaxLines) ;     // at least 1000; trims at once if there are more lines
void MessagePaneSetKeep (MessagePaneId Header) ;    // 0: none

// appends are queued and written in one go: at the end of a batch, or within about 50 ms
void MessagePaneBeginBatch (void) ;
void MessagePaneEndBatch (void) ;
void MessagePaneFlush (void) ;

void MessagePaneCopy (bool AllIfNoSelection) ;      // the selection to the clipboard (or all of the text)
void MessagePaneSelectAll (void) ;
bool MessagePaneHasSelection (void) ;
bool MessagePaneIsEmpty (void) ;
bool MessagePaneHasFocus (void) ;
bool MessagePaneSelectedLine (std::string *Text) ;  // the selection, in ANSI, if it is within one line and not empty

// Find: the next match of Text (ANSI) after the selection, or before it with Reverse, going on from the other end of
// the text when there is none; Flags are Scintilla's SCFIND_*. The closed blocks that hide a match are opened; it is
// selected and scrolled into view. Returns whether there was one.
bool MessagePaneSearch (const char *Text, int Flags, bool Reverse) ;
bool MessagePaneSearchRefused (void) ;              // the last search found nothing because C++ <regex> refused it
void MessagePaneFoldAll (bool Expanded) ;           // every block closed (or every one opened)
void MessagePaneZoom (int Step) ;                   // 1 larger, -1 smaller, 0 back to the font's size
bool MessagePaneCaretPoint (POINT *ScreenPoint) ;   // where a context menu asked for by keyboard goes
bool MessagePaneGetReference (const POINT *ScreenPoint, MessagePaneReference *Reference) ;   // NULL: the caret's line

#endif // MSGPANE_H_INCLUDED
