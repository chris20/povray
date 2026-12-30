//******************************************************************************
///
/// @file windows/pvunderlaygui.h
///
/// The render shown under the text of a pane: the panes, the settings and the
/// timer (pvunderlaygui.cpp), and what the editor, the render window and the
/// settings code call.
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

#ifndef POVRAY_WINDOWS_PVUNDERLAYGUI_H
#define POVRAY_WINDOWS_PVUNDERLAYGUI_H

#include <windows.h>

#include <vector>

#include "pvunderlay.h"

namespace povwin
{

// the kinds of pane the picture can be shown under (the bits of UnderlaySettings::Panes are 1 << kind)
enum UnderlayPaneKind
{
  upkEditor = 0,
  upkMessages = 1
} ;

// ---- called by the editor (cmedit) on the UI thread; the test program has inert ones (tests\windows\hoststubs.cpp) --

// a Scintilla window of the editor or the message pane was made: it gets the function while its kind is chosen
void UnderlayPaneOpened (HWND Window, int Kind) ;
// the window goes (before or after it is destroyed): its function is removed and the window forgotten
void UnderlayPaneClosing (HWND Window) ;
// the pane's default text and background colors were set (a theme, a scheme, the user's colors): the strength
// limit follows them
void UnderlayPaneStyled (HWND Window, COLORREF Text, COLORREF Back) ;
// The window is about to paint (WM_PAINT or WM_PRINTCLIENT, before Scintilla handles it). While it shows the picture,
// the rows on which the picture is held back (pvunderlay.h: the caret's line in the editor, the selections in both
// panes) are measured now (UnderlayMeasureRows), and when they changed the pixel rows of the ranges that went and of
// those that came, with their fades, are added to what is painted. Every change of the caret, a selection, the scroll
// position, the zoom, the font, the window's size or the tab shown is followed by a paint, and so measured before it.
void UnderlayPanePaint (HWND Window) ;
// an editor window got its file's name, or the name changed (open, Save As; NULL or empty: a new file with no name):
// the window shows the picture only while that file belongs to it
void UnderlayPaneFile (HWND Window, const char *FileName) ;
// the text of an editor window's file changed (it left its saved state, or the file was loaded again): a picture
// whose render read the file before is earlier from now on
void UnderlayPaneTextChanged (HWND Window) ;
// something that can move the end of an editor window's text changed (its text, the zoom, the font or a style, the
// tab width, word wrap, the error text beside a line): with the picture shown beside the window's text, where that ends
// (EditUnderlayTextEdge) is measured again once nothing like that has happened for 250 ms; never in the paint
void UnderlayPaneTextMoved (HWND Window) ;
// The editor has laid its windows out again (the message pane shown, hidden or dragged under the file windows, the main
// window resized): the picture's place under the file in view is measured again at once, and a window that no longer
// shows what belongs there is painted again. The place itself does not follow the message pane: it is the room the
// file's text would have with no pane under it (EditUnderlayPlace), so the pane coming or going leaves the picture
// where it is and as large as it is.
void UnderlayPanesMoved (void) ;

// ---- in the editor (cmedit, display.cpp) ---------------------------------------------------------------------------

// The room the text of the file window Window would have with no message pane under the window, in the window's client
// coordinates as they are now: its text area, as high and as wide as it would then be (pvunderlay.h,
// UnderlayTallerClient: a text that fits in the taller window needs no vertical scroll bar there). The render's picture
// is placed in it, and the window and the message pane under it each show the part they cover. False when it cannot be
// told (no such window). Never called in a paint of Scintilla's.
bool EditUnderlayPlace (HWND Window, UnderlayRect *Place) ;

// Where the text of the editor window Window ends, in pixels from its text area's left edge with the view not scrolled
// sideways: the right end of the document's widest line, plus a margin of 18 pixels at 96 dpi; false when in doubt
// (word wrap on, annotations shown, a file too large to scan, a window that is not the editor's)
bool EditUnderlayTextEdge (HWND Window, int *Edge) ;

// The rows of a Scintilla window (an editor window, or the message pane) on which the picture is held back, as ranges
// of its pixel rows (pvunderlay.h, UnderlayRows): with CaretLine the caret's line, and every row that holds a part of
// a selection; only what lies within FadeLines + 1 rows of the view. TextHeight: the height of a text row
// (SCI_TEXTHEIGHT). False when the window is no Scintilla window. Never called in a paint of Scintilla's.
bool UnderlayMeasureRows (HWND Window, bool CaretLine, int FadeLines, UnderlayRows *Rows, int *TextHeight) ;

// ---- called by the host --------------------------------------------------------------------------------------------

// the settings read at start (read_INI_settings); applied as the panes come
void UnderlayLoad (const UnderlaySettings &Settings) ;
// the settings in effect
UnderlaySettings UnderlayCurrent (void) ;
// Changed settings at run time (a menu, the small window): everything follows them, and those that differ from what the
// settings file holds are written. With Store false they are not written yet, only with the next call that stores: for a
// slider that is being dragged.
void UnderlayApply (const UnderlaySettings &Settings, bool Store = true) ;
// WM_SETTINGCHANGE or WM_SYSCOLORCHANGE: high contrast switched on or off
void UnderlaySystemChanged (void) ;
// A render starts (Scene: the main scene it was started with) or has ended (render_stopped): the picture is followed
// while it runs, and taken once more at the end. A start makes the render the job in hand; it does not change whose
// the picture is (the owner changes when the picture is replaced, UnderlayFollowOwner).
void UnderlayRenderStarted (const char *Scene) ;
void UnderlayRenderStopped (void) ;
// The render window shows other pixels without a render: a picture file has been opened, or its exposure changed
// (pvpicturewin.cpp). The panes and Peek show them.
void UnderlayPictureReplaced (void) ;
// The owner of the picture brought up to date (pvunderlay.h, UnderlayOwnerFollow) with the picture's generation (that
// of the copy the panes show while one is held, else the render window's as it is now: so the owner never changes
// before the picture shown does), the job in hand and a copy of the session's set of files read, taken now when needed; each window's membership follows,
// and a window whose membership changed is painted again. Called from the timer while a render runs (whenever the
// picture changed), from UnderlayRenderStopped, when the underlay is switched on, and before Peek decides whether it
// may show.
void UnderlayFollowOwner (void) ;
// whether a render's request to show its window may be kept back ([RenderWindow] UnderlayHideRenderWindow, the
// underlay on and Windows' high contrast off); any thread. The request is then handed to the UI thread, which asks
// UnderlayPictureOnShow.
bool UnderlayHidesRenderWindow (void) ;
// The UI thread, for a render's request to show its window, which comes before the render's first pixels (the owner
// is still the previous picture's, and is not changed here): true when the picture of the render in hand will be on
// show, so that the window stays hidden: the message pane is visible and shows the picture, or the current editor tab
// (the visible editor window) belongs to the job in hand (UnderlayJobHas, with the session's files read as they are
// now) and the editor shows the picture.
bool UnderlayPictureOnShow (void) ;
// The UI thread kept a render's window hidden (UnderlayPictureOnShow was true). Remembered until the window is shown
// or hidden by any means (UnderlayRenderWindowShownOrHidden) or a render starts. While remembered, a change of
// settings that leaves the picture no longer on show, or turns UnderlayHideRenderWindow off, shows the window as Show
// Render Window does (UnderlayShowRenderWindow). A change of tab does not.
void UnderlayKeptRenderWindowBack (void) ;
// pvdisplay.cpp calls this when the render window is shown or hidden (any thread)
void UnderlayRenderWindowShownOrHidden (void) ;
// the main window's timer (every 250 ms): the status line's text about an earlier picture is put up again when
// something cleared it, and taken down when it no longer applies; and the small window's line of text follows
void UnderlayStatusTick (void) ;
// what there is to see behind the text now (pvunderlay.h), for the small window's line of text
UnderlaySight UnderlaySightNow (void) ;
// whether Windows' high contrast is on (the underlay is not shown then)
bool UnderlayHighContrast (void) ;
// the text area of the current tab, in screen coordinates: of a file's window as it is with no message pane under it, else
// of the message pane; false when neither is in view
bool UnderlayTextArea (RECT *Area) ;
// the editor made another tab current: where the text of the window now shown ends is measured again, for a picture beside
// it (and Peek ends)
void UnderlayTabChanged (void) ;

// Peek at Render (CM_RENDERPEEK): the whole picture, at full strength, in a window over the current editor window's
// text, whatever the Render Underlay setting. It may show while the current tab is a file that belongs to the picture
// (the owner brought up to date first), there is a picture (the copy held, or with no pane chosen the render window's
// as it is then, copied for Peek and let go when it ends) and Windows' high contrast is off; else the status line says
// why. FromKey: the command came from its key (an accelerator): it shows while that key is held and ends when it goes
// up, and the key's repeats are ignored; otherwise it shows until ended, and the command again ends it. Nothing in the
// editor changes; keys and characters meant for it are dropped while Peek shows.
void UnderlayPeekCommand (bool FromKey) ;
// whether Peek may show now (the menu item is greyed while it may not)
bool UnderlayPeekAvailable (void) ;
// Peek ends, if it shows: a menu opened, the program was deactivated
void UnderlayPeekEnd (void) ;
// The main message loop gives every message to this first. It notes each key that goes down (UnderlayPeekCommand reads
// it), and while Peek shows: Escape ends it, the held key's repeats are swallowed and its release ends it, and the
// editor window's keys, characters and wheel turns are kept from it. Returns 0: handle the message as usual; 1: drop
// it; 2: let it act only as an accelerator (TranslateAccelerator), and drop it otherwise.
int UnderlayPeekFilter (const MSG *Message) ;
// the program ends: the timer and the memory go
void UnderlayShutdown (void) ;

// ---- in the host's own files ---------------------------------------------------------------------------------------

// pvmisc.cpp: keys in [RenderWindow] of pvengine.ini. Read: those of Names (ended by NULL) that the file has. Written: all
// that are given.
UnderlayKeys ReadUnderlayKeys (const char * const *Names) ;
void WriteUnderlayKeys (const UnderlayKeys &Keys) ;

// pvdisplay.cpp: the render window's picture, copied under the lock that guards its bitmap, as UnderlayScale takes
// it (24 bits, blue green red, rows from the bottom, padded to four bytes), with the picture's generation read under
// the same lock; false when there is none: no display, or a bitmap cleared that no render has drawn into since. With
// Bits NULL nothing is copied: only whether there is one, its size and the generation
bool UnderlayCopyPicture (std::vector<unsigned char> *Bits, int *Width, int *Height, unsigned *Generation) ;
// pvdisplay.cpp: a number that changes whenever the picture may have changed
unsigned UnderlayPictureChanges (void) ;
// pvdisplay.cpp: the picture's generation, a number that moves when, and only when, a render's display takes the
// render window's picture over (from then on the window holds that render's picture, not the one before)
unsigned UnderlayPictureGeneration (void) ;

// pvengine.cpp: a copy of the set of files the render session has read (vfeWinSession::CopyReadFiles), taken under its
// lock
void UnderlayReadFiles (std::set<std::string> *Files) ;
// pvengine.cpp: the render window as Show Render Window shows it, when there is one and it is hidden, but for the keyboard,
// which stays where the settings are changed; whether a render's window is on the screen (one with an opened picture is
// not a render's); and that window hidden as Hide Render Window hides it
void UnderlayShowRenderWindow (void) ;
bool UnderlayRenderWindowVisible (void) ;
void UnderlayHideRenderWindow (void) ;
// pvengine.cpp: the status line's message part: its text, and a new text
std::string UnderlayStatusText (void) ;
void UnderlaySetStatusText (const char *Text) ;

// pvunderlaydlg.cpp: the Render Underlay sub-menu's radio marks, tick and greying set as the settings are (in every
// copy of the sub-menu), and the controls of the small window with the settings, when it is open; the sub-menu's commands
// (CM_UNDERLAYOFF to CM_UNDERLAYSETTINGS, resource.h), each applied and written at once; CM_UNDERLAYSETTINGS opens the
// small window, or brings it to the front
void UnderlayMenus (void) ;
void UnderlayCommand (UINT Id) ;
// pvunderlaydlg.cpp: the main message loop gives every message that UnderlayPeekFilter left alone to this. True: it was the
// small window's, and has been handled, a key of the editor's commands among them (EditBesideKey). False: any other, and a
// key of the main window's commands, which its accelerators handle.
bool UnderlayWindowMessage (MSG *Message) ;
// pvunderlaydlg.cpp: the small window's line of text brought up to date (UnderlayStatusTick calls it)
void UnderlayWindowTick (void) ;
// pvunderlaydlg.cpp: Peek at Render's item in every menu greyed while a menu is open (InMenuLoop) and Peek may not
// show, and enabled again when the menu closes: the item's key is an accelerator, which Windows does not send for a
// greyed item, and the key says itself why Peek does not show
void UnderlayPeekMenu (bool InMenuLoop) ;

}
// end of namespace povwin

#endif // POVRAY_WINDOWS_PVUNDERLAYGUI_H
