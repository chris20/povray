//******************************************************************************
///
/// @file windows/cmedit/msgpane.h
///
/// The message pane: a read-only Scintilla view of the host's messages. The
/// host owns the container window and the text; the pane shows it.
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

// Plain functions with C++ linkage in the global namespace, like pvdpi.h, so that the host (namespace povwin) can
// include this without the editor's headers. Text is given in the system ANSI code page; the pane converts it.
// Every function must be called on the thread that created the pane (the UI thread).

// the pane's own kinds of line; the host maps its msgtype values onto these
enum MessagePaneKind
{
  mpkNormal = 0,
  mpkWarning,
  mpkError,
  mpkDebug,
  mpkDivider,                                       // shown as an empty line with a rule under it; its text is ignored
  mpkCount
} ;

struct MessagePaneStyle
{
  const char  *FontName ;
  int         FontSize ;                            // points
  int         FontWeight ;                          // FW_*
  COLORREF    Background ;
  COLORREF    Colours [mpkCount] ;                  // text colour per kind (that of mpkDivider is the rule's)
} ;

bool MessagePaneCreate (HWND Container) ;           // the Scintilla window, a child filling Container
void MessagePaneDestroyed (void) ;                  // Container is going (its WM_DESTROY): forget the windows
HWND MessagePaneWindow (void) ;                     // the Scintilla window, or NULL
void MessagePaneSetStyle (const MessagePaneStyle *Style) ;   // font and colours, applied at once
void MessagePaneDpiChanged (int Dpi) ;              // rescale the pixel sizes the pane sets itself
void MessagePaneForward (UINT message, WPARAM wParam, LPARAM lParam) ;   // WM_SETTINGCHANGE, WM_SYSCOLORCHANGE
void MessagePaneResize (int Width, int Height) ;    // Container's WM_SIZE
void MessagePaneNotify (const NMHDR *Header) ;      // Container's WM_NOTIFY from the Scintilla window

// lines: a complete line goes before the open line, if any; the open line is the unfinished last line
void MessagePaneAddLine (MessagePaneKind Kind, const char *Text, size_t Length) ;
void MessagePaneSetOpenLine (MessagePaneKind Kind, const char *Text, size_t Length) ;   // show or update it
void MessagePaneCloseOpenLine (MessagePaneKind Kind, const char *Text, size_t Length) ; // it becomes a complete line
void MessagePaneReplaceLastLine (MessagePaneKind Kind, const char *Text, size_t Length) ; // the last complete line
void MessagePaneClear (void) ;

// appends are queued and written in one go: at the end of a batch, or within about 50 ms
void MessagePaneBeginBatch (void) ;
void MessagePaneEndBatch (void) ;
void MessagePaneFlush (void) ;

void MessagePaneCopy (bool AllIfNoSelection) ;      // the selection to the clipboard (or all of the text)
void MessagePaneSelectAll (void) ;
bool MessagePaneHasSelection (void) ;
bool MessagePaneIsEmpty (void) ;
bool MessagePaneCaretPoint (POINT *ScreenPoint) ;   // where a context menu asked for by keyboard goes

#endif // MSGPANE_H_INCLUDED
