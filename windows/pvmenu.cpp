//******************************************************************************
///
/// @file windows/pvmenu.cpp
///
/// This module implements menu-related routines for the Windows build of POV.
///
/// @author Christopher J. Cason.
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
//*******************************************************************************

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commctrl.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvcommands.h"
#include "pvedit.h"
#include "pvdisplay.h"
#include "pvmenustate.h"
#include "pvsections.h"
#include "pvsizes.h"
#include "pvunderlaygui.h"
#include "cmedit\msgpane.h"
#include "base/builtinfiles.h"

#ifdef RTR_SUPPORT
  #include "rtrsupport.h"
#endif

// this must be the last file included
#include "syspovdebug.h"

using namespace pov_frontend ;

namespace povwin
{

HMENU                   hMenuBar ;              // the menu bar of the main window, made from the table in pvcommands.cpp

extern HWND             main_window ;
extern HWND             toolbar_window ;
extern HWND             rebar_window ;
extern HWND             toolbar_combobox ;
extern int              tb_combo_sel ;
extern char             SecondaryRenderIniFileName [_MAX_PATH] ;
extern char             SecondaryRenderIniFileSection [SectionNameSize] ;
extern bool             rendering ;
extern bool             rendersleep ;
extern bool             use_taskbar ;
extern bool             use_toolbar ;
extern char             command_line [_MAX_PATH * 3] ;
extern char             source_file_name [_MAX_PATH] ;

static bool             MenuOpen ;
static bool             RenderBegun ;           // from before a render starts until it has ended

// the state of a command's button on the toolbar, and of its menu entry
bool PVEnableMenuItem (UINT idItem, UINT state)
{
  EnableMenuItem (hMenuBar, idItem, state) ;
  SendMessage (toolbar_window, TB_ENABLEBUTTON, idItem, MAKELONG (state == MF_ENABLED, 0)) ;
  if (idItem == CM_RENDERCLOSE)
  {
    SendMessage (toolbar_window, TB_HIDEBUTTON, CM_RENDERSHOW, MAKELONG (state == MF_ENABLED, 0)) ;
    SendMessage (toolbar_window, TB_HIDEBUTTON, CM_RENDERCLOSE, MAKELONG (state != MF_ENABLED, 0)) ;
  }
  return (true) ;
}

bool PVCheckMenuItem (UINT idItem, UINT state)
{
  CheckMenuItem (hMenuBar, idItem, state) ;
  return (true) ;
}

bool PVCheckMenuRadioItem (UINT idFirst, UINT idLast, UINT idItem)
{
  CheckMenuRadioItem (hMenuBar, idFirst, idLast, idItem, MF_BYCOMMAND) ;
  return (true) ;
}

// before the settings are read, which set ticks
void init_menus (void)
{
  hMenuBar = MakeMenuBar () ;
}

void MenuIsOpen (bool Open)
{
  MenuOpen = Open ;
}

// The picture that the last render has written. A render that runs, was broken off or wrote no file has none.
std::string LastPictureFile (void)
{
  char        name [_MAX_PATH * 2] ;
  char        directory [_MAX_PATH * 2] ;

  GetHKCU ("LastRender", "OutputFile", "", name, sizeof (name)) ;
  GetHKCU ("LastRender", "CurrentDirectory", "", directory, sizeof (directory)) ;
  return (LastPicture (name, directory)) ;
}

// ---- the menu Size and Quality: the sizes of the list on the toolbar

static std::vector<SizeSection> Sizes ;         // the sections of the file with the sizes
static int              ChosenSize = -1 ;       // the one that is chosen on the toolbar
static std::vector<SizeEntry> SizeMenu ;        // what the menu shows of them
static int              ChosenSizeEntry = -1 ;

// fills the list on the toolbar from the file, and selects the chosen section, or the first when it is not there
void FillSizeList (void)
{
  extract_ini_sections_ex (SecondaryRenderIniFileName, toolbar_combobox) ;
  SendMessage (toolbar_combobox, CB_ADDSTRING, 0, (LPARAM) "More Resolutions ...") ;
  tb_combo_sel = std::max (select_combo_item_ex (toolbar_combobox, SecondaryRenderIniFileSection), 0) ;
}

// The menu follows the list on the toolbar. The file is read again when it has been changed, and then the list shows what is in
// it as well: one of the tools that come with the program opens the file in the editor.
static void UpdateSizes (void)
{
  static std::string        file ;              // what was read last
  static FILETIME           written ;
  WIN32_FILE_ATTRIBUTE_DATA now = { 0 } ;
  char                      name [256] = "" ;
  int                       chosen ;

  // (another file that is not there has no sizes; one that has been taken away meanwhile leaves its own in the list and in the menu)
  const bool  there = GetFileAttributesEx (SecondaryRenderIniFileName, GetFileExInfoStandard, &now) != 0 ;
  const bool  other = file != SecondaryRenderIniFileName ;
  const bool  changed = other || (there && CompareFileTime (&written, &now.ftLastWriteTime) != 0) ;
  if (changed)
  {
    std::ifstream in (SecondaryRenderIniFileName, std::ios::binary) ;
    Sizes = ReadSizes (std::string (std::istreambuf_iterator<char> (in), std::istreambuf_iterator<char> ())) ;
    if (!other)
      FillSizeList () ;
    file = SecondaryRenderIniFileName ;
    written = now.ftLastWriteTime ;
  }

  const LRESULT selected = SendMessage (toolbar_combobox, CB_GETCURSEL, 0, 0) ;
  if (SendMessage (toolbar_combobox, CB_GETLBTEXTLEN, selected, 0) < (LRESULT) sizeof (name))
    SendMessage (toolbar_combobox, CB_GETLBTEXT, selected, (LPARAM) name) ;
  for (chosen = (int) Sizes.size () - 1 ; chosen >= 0 && _stricmp (Sizes [chosen].Name.c_str (), name) != 0 ; chosen--) ;
  if (!changed && chosen == ChosenSize)
    return ;

  std::vector<MenuListEntry> entries ;
  ChosenSize = chosen ;
  SizeMenu = SizeEntries (Sizes) ;
  LimitEntries (SizeMenu, CM_LASTSIZE - CM_FIRSTSIZE + 1, EntryOfSection (SizeMenu, Sizes, chosen)) ;
  ChosenSizeEntry = EntryOfSection (SizeMenu, Sizes, chosen) ;
  for (int i = 0 ; i < (int) SizeMenu.size () ; i++)
  {
    MenuListEntry entry = { SizeMenu [i].Text, CM_FIRSTSIZE + i, NULL, MFT_RADIOCHECK, i == ChosenSizeEntry ? (UINT) MFS_CHECKED : 0 } ;
    entries.push_back (entry) ;
  }
  SetMenuList (hMenuBar, CM_LISTSIZES, entries) ;
}

// as if it had been chosen in the list on the toolbar
static void ChooseSection (int Section)
{
  if (select_combo_item_ex (toolbar_combobox, &Sizes [Section].Name [0]) >= 0)
    SendMessage (main_window, WM_COMMAND, MAKEWPARAM (0, CBN_SELCHANGE), (LPARAM) toolbar_combobox) ;
}

// an entry of the menu; smooth edges stay as they are if the size has both
void ChooseSize (int Entry)
{
  UpdateSizes () ;
  if (Entry < (int) SizeMenu.size ())
    ChooseSection (SectionOfEntry (SizeMenu [Entry], ChosenSize >= 0 && Sizes [ChosenSize].Smooth)) ;
}

void ToggleSmoothEdges (void)
{
  UpdateSizes () ;
  if (ChosenSizeEntry >= 0)
    ChooseSection (SectionOfEntry (SizeMenu [ChosenSizeEntry], !Sizes [ChosenSize].Smooth)) ;
}

// ---- Select Area to Render: the next drag in the render window marks the part to render

static const char SelectAreaText [] = "Select an area to render: drag over it in the render window. Esc ends this." ;

// what the render window shows, if it is the picture of a render, and large enough to have a part
static WinLegacyDisplay *RenderedPicture (void)
{
  WinLegacyDisplay *display = dynamic_cast<WinLegacyDisplay *> (GetRenderWindow ()) ;
  const bool        rendered = display != NULL && display->IsRender () && WinLegacyDisplay::CopyPicture (NULL, NULL, NULL, NULL) ;

  return (rendered && display->GetWidth () >= 2 && display->GetHeight () >= 2 ? display : NULL) ;
}

void SelectArea (void)
{
  WinLegacyDisplay *picture = RenderedPicture () ;

  if (picture == NULL || rendering)
    return ;
  SendMessage (main_window, WM_COMMAND, CM_RENDERSHOW, 0) ;
  if (IsIconic (picture->GetHandle ()))
    ShowWindow (picture->GetHandle (), SW_RESTORE) ;
  SetForegroundWindow (picture->GetHandle ()) ;
  picture->SelectArea (true) ;
  say_status_message (StatusMessage, SelectAreaText) ;
}

// An area has been marked, or none is wanted any more. True if there was something to end.
bool EndSelectArea (void)
{
  WinLegacyDisplay *display = dynamic_cast<WinLegacyDisplay *> (GetRenderWindow ()) ;

  if (display == NULL || !display->SelectsArea ())
    return (false) ;
  display->SelectArea (false) ;
  if (UnderlayStatusText () == SelectAreaText)
    say_status_message (StatusMessage, "") ;
  return (true) ;
}

// what the states of the program's entries depend on, as it is at this moment
static MenuFacts FactsNow (void)
{
  MenuFacts       facts ;
  vfeWinSession&  session (GetSession ()) ;
  const unsigned  flags = EditGetFlags () ;

  facts.Failed = session.BackendFailed () ;
  facts.Rendering = rendering || RenderBegun ;
  facts.Stopping = session.GetBackendState () >= kStopping ;
  facts.Pausable = session.IsPausable () ;
  facts.Paused = rendersleep ;

  // the file in front is what Start Rendering renders: one that has changed is saved first, and gets its name then. On the
  // Messages tab it is the scene that was rendered last, or what the toolbar's command line names.
  if ((flags & EDIT_MSG_SELECTED) != 0)
  {
    facts.SceneInFront = source_file_name [0] != '\0' ;
    facts.ToRender = facts.SceneInFront || command_line [0] != '\0' ;
  }
  else if ((flags & EDIT_HAS_NAME) != 0)
    facts.SceneInFront = facts.ToRender = !IsBuiltinFilePath (ASCIItoUCS2String (EditGetFilename (false))) ;
  else
    facts.ToRender = (flags & EDIT_CURRENT_MODIFIED) != 0 ;

  // (a render whose picture Windows cannot draw has none)
  facts.RenderWindow = GetRenderwinHandle () != NULL ;
  facts.RenderWindowShown = facts.RenderWindow && IsWindowVisible (GetRenderwinHandle ()) ;
  facts.FinishedPicture = RenderedPicture () != NULL ;
  facts.LastPicture = !LastPictureFile ().empty () ;
  facts.SampleScenes = (flags & EDIT_CAN_OPEN) != 0 && !SampleScenes (DocumentsPath).empty () ;
  facts.SmoothPair = ChosenSizeEntry >= 0 && SizeMenu [ChosenSizeEntry].Plain >= 0 && SizeMenu [ChosenSizeEntry].Smooth >= 0 ;
  facts.Smooth = ChosenSize >= 0 && Sizes [ChosenSize].Smooth ;
  facts.Messages = !MessagePaneIsEmpty () ;
  facts.Toolbar = rebar_window != NULL ;
  facts.ToolbarShown = use_toolbar ;
  facts.TrayIcon = use_taskbar ;
  // its key acts whatever there is to show: it is only the entry that is gray without a picture
  facts.PeekPossible = !MenuOpen || UnderlayPeekAvailable () ;
#if POV_RAY_HAS_UPDATE_CHECK
  facts.UpdateCheck = true ;
#endif
  return (facts) ;
}

// The entries of the menu bar that belong to the program, before a menu opens, and before a key acts that stands for one
// of them (Windows asks for the states then too, and a gray entry makes its key dead).
void UpdateMenuBar (void)
{
  UpdateSizes () ;
  for (const MenuEntryState& s : MenuStates (FactsNow ()))
  {
    EnableMenuItem (hMenuBar, s.Id, MF_BYCOMMAND | (s.Enabled ? MF_ENABLED : MF_GRAYED)) ;
    CheckMenuItem (hMenuBar, s.Id, MF_BYCOMMAND | (s.Checked ? MF_CHECKED : MF_UNCHECKED)) ;
  }
}

// the command of the main window that a key stands for, or 0
static WORD CommandOfKey (const MSG& Message)
{
  if (Message.message != WM_KEYDOWN && Message.message != WM_SYSKEYDOWN)
    return (0) ;

  const HACCEL        table = EditGetAccelerators () ;
  const int           held = FVIRTKEY | (GetKeyState (VK_CONTROL) < 0 ? FCONTROL : 0) | (GetKeyState (VK_SHIFT) < 0 ? FSHIFT : 0) |
                             (GetKeyState (VK_MENU) < 0 ? FALT : 0) ;
  std::vector<ACCEL>  keys (CopyAcceleratorTable (table, NULL, 0)) ;

  keys.resize (CopyAcceleratorTable (table, keys.data (), (int) keys.size ())) ;
  for (const ACCEL& k : keys)
    if (k.key == Message.wParam && (k.fVirt & (FVIRTKEY | FCONTROL | FSHIFT | FALT)) == held)
      return (k.cmd) ;
  return (0) ;
}

// A key of the main window, wherever the keyboard is. True: it was one, and is done with. Windows makes the command of it, but for a command
// that stands in the menu bar it has two gaps, which matter for those that start and stop a render: a minimized window gets no such command,
// though the render window can be in use then, and nobody says why nothing happens when the entry is gray.
bool ProgramKey (MSG *Message)
{
  if ((Message->message == WM_KEYDOWN || Message->message == WM_SYSKEYDOWN) && EditKeyIsTyped ((UINT) Message->wParam))
    return (false) ;

  const WORD          command = CommandOfKey (*Message) ;

  if (command == CM_STARTRENDER || command == CM_STOPRENDER)
  {
    const std::string why = command == CM_STARTRENDER ? WhyNoRender (FactsNow ()) : std::string () ;
    if (!why.empty ())
    {
      say_status_message (StatusMessage, why.c_str ()) ;
      return (true) ;
    }
    if (IsIconic (main_window))
    {
      SendMessage (main_window, WM_COMMAND, MAKEWPARAM (command, 1), 0) ;
      return (true) ;
    }
  }
  return (TranslateAccelerator (main_window, EditGetAccelerators (), Message) != 0) ;
}

// A render is about to start, or has ended. The menu bar shows it at once, for whoever reads it without opening a menu.
void RenderIsBegun (bool Begun)
{
  RenderBegun = Begun ;
  if (Begun)
    EndSelectArea () ;
  UpdateMenuBar () ;
}

static std::string KeyOf (int Id)
{
  return (EditMenuKeyText (Id)) ;
}

// a right-click menu, in which can be chosen what can be chosen in the menu bar at this moment
HMENU ClickMenuNow (int Menu)
{
  // (the entry for the picture in place of the text is gray in an open menu while there is none, but not for its key)
  MenuIsOpen (true) ;
  SendMessage (main_window, WM_INITMENU, (WPARAM) hMenuBar, 0) ;
  MenuIsOpen (false) ;
  return (MakeClickMenu (Menu, hMenuBar, KeyOf)) ;
}

// shows one, and sends what is chosen in it to the main window, as a menu of the bar does
void ShowClickMenu (HMENU Menu, POINT Point)
{
  const int id = TrackClickMenu (Menu, Point, main_window) ;

  if (id != 0)
    PostMessage (main_window, WM_COMMAND, (WPARAM) id, 0) ;
}

// what a button of the toolbar does, and its key; valid until the next call
const char *ToolbarTip (int Id)
{
  static std::string tip ;

  tip = CommandTip (Id, KeyOf) ;
  return (tip.c_str ()) ;
}

// the page of the help about the menu in which F1 was pressed
const char *OpenMenuHelp (const HELPINFO *Info)
{
  const int menu = MenuNumber (hMenuBar, (HMENU) Info->hItemHandle) ;

  return (MenuHelpKeyword (menu != 0 ? menu : Info->iCtrlId)) ;
}

#ifdef RTR_SUPPORT

// the name of the capture device that the command CM_FIRSTVIDEOSOURCE + n chooses, the n-th of those present now, or NULL
const char *get_video_source_name (UINT id)
{
  static std::string       name ;
  std::vector<std::string> found ;
  std::vector<std::string> names ;

  // the search is bounded: a hanging driver must not hold the program. A name that occurs twice stands for the first
  // device that has it.
  GetVideoSourceNames (found) ;
  for (const std::string& s : found)
    if (std::find (names.begin (), names.end (), s) == names.end ())
      names.push_back (s) ;
  if (id < CM_FIRSTVIDEOSOURCE || id - CM_FIRSTVIDEOSOURCE >= names.size ())
    return (NULL) ;
  name = names [id - CM_FIRSTVIDEOSOURCE] ;
  return (name.c_str ()) ;
}

#endif

}
