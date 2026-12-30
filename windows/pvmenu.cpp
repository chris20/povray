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

// REMOVAL OF NON-EXPERT MENUS (August 1998) ... the 'non-expert menus' option
// was removed. This leaves some of this code redundant, but here it is anyhow ...

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commctrl.h>
#include <setjmp.h>
#include <string.h>

#include <algorithm>

#include "pvengine.h"
#include "resource.h"
#include "pvedit.h"
#include "pvdisplay.h"

#ifdef RTR_SUPPORT
  #include "rtrsupport.h"
#endif

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

bool                    MenuBarDraw = false ;
char                    WindowList[MAX_EDITORS + 1][_MAX_PATH];
HMENU                   hMainMenu ;
HMENU                   hMenuBar ;
HMENU                   hPopupMenus ;
HMENU                   hFileMenu ;
HMENU                   hEditMenu ;
HMENU                   hRenderMenu ;
HMENU                   hOptionsMenu ;
HMENU                   hToolsMenu ;
HMENU                   hPluginsMenu ;
HMENU                   hHelpMenu ;
HMENU                   hOldRenderwinMenu ;
HMENU                   hNewRenderwinMenu ;
HMENU                   hVidcapMenu ;

extern HWND             main_window ;
extern HWND             toolbar_window ;
extern bool             RenderwinIsChild ;
extern bool             preserve_bitmap ;
extern bool             rendering ;
extern bool             render_auto_close ;
extern bool             IsVista ;
extern unsigned         renderwin_8bits ;

bool PVEnableMenuItem (UINT idItem, UINT state)
{
  EnableMenuItem (hPopupMenus, idItem, state) ;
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
  CheckMenuItem (hPopupMenus, idItem, state) ;
  CheckMenuItem (hMenuBar, idItem, state) ;
  return (true) ;
}

bool PVCheckMenuRadioItem (UINT idFirst, UINT idLast, UINT idItem)
{
  CheckMenuRadioItem (hPopupMenus, idFirst, idLast, idItem, MF_BYCOMMAND) ;
  CheckMenuRadioItem (hMenuBar, idFirst, idLast, idItem, MF_BYCOMMAND) ;
  return (true) ;
}

bool PVModifyMenu (UINT idItem, UINT flags, UINT idNewItem, LPCSTR lpNewItem)
{
  ModifyMenu (hPopupMenus, idItem, flags, idNewItem, lpNewItem) ;
  ModifyMenu (hMenuBar, idItem, flags, idNewItem, lpNewItem) ;
  MenuBarDraw = true ;
  return (true) ;
}

// a menu item's text with the key of an editor key map command after the tab ("Start Rendering\tAlt+G"); the
// main window's keys are in that key map (pvedit-keys.ini)
std::string menu_text_with_key (const char *Text, const char *Command)
{
  std::string key = EditKeyText (Command) ;

  return (key.empty () ? std::string (Text) : std::string (Text) + "\t" + key) ;
}

// the key shown after the tab of one item, wherever the item is in the menu; the item keeps its state
static void set_menu_key (HMENU hMenu, UINT idItem, const char *Command)
{
  char        str [256] ;

  if (GetMenuString (hMenu, idItem, str, sizeof (str), MF_BYCOMMAND) <= 0)
    return ;
  char *tab = strchr (str, '\t') ;
  if (tab != NULL)
    *tab = '\0' ;
  std::string text = menu_text_with_key (str, Command) ;
  MENUITEMINFO info ;
  memset (&info, 0, sizeof (info)) ;
  info.cbSize = sizeof (info) ;
  info.fMask = MIIM_STRING ;
  info.dwTypeData = (LPSTR) text.c_str () ;
  SetMenuItemInfo (hMenu, idItem, FALSE, &info) ;
}

// the main window's menu items whose commands are in the editor's key map, and the command whose first key each shows
void set_menu_keys (void)
{
  static const struct { UINT Id ; const char *Command ; } items [] =
  {
    { CM_FILERENDER,      "Render" },
    { CM_SOURCEFILE,      "SelectFileAndRender" },
    { CM_FILEQUEUE,       "FileQueue" },
    { CM_SHOWMAINWINDOW,  "SystemTray" },
    { CM_HELPABOUT,       "About" },
    { CM_FILEEXIT,        "Exit" },
    { CM_HELPPOVWIN,      "Help" },
    { CM_RENDERPEEK,      "PeekAtRender" },
  } ;

  for (size_t i = 0 ; i < sizeof (items) / sizeof (items [0]) ; i++)
  {
    set_menu_key (hMenuBar, items [i].Id, items [i].Command) ;
    set_menu_key (hPopupMenus, items [i].Id, items [i].Command) ;
  }
  DrawMenuBar (main_window) ;
}

bool PVDeleteMenuItem (UINT idItem)
{
  DeleteMenu (hPopupMenus, idItem, MF_BYCOMMAND) ;
  DeleteMenu (hMenuBar, idItem, MF_BYCOMMAND) ;
  return (true) ;
}

int find_menuitem (HMENU hMenu, LPCSTR title)
{
  int         max = GetMenuItemCount (hMenu) ;
  char        str [256] ;

  if (title[0] == '\0')
    return (-1);
  for (int i = 0 ; i < 64 ; i++)
    if (GetMenuString (hMenu, i, str, sizeof (str) - 1, MF_BYPOSITION) > 0)
      if (strcmp (title, str) == 0)
        return (i) ;
  return (-1) ;
}

void init_menus (void)
{
  hPopupMenus = LoadMenu (hInstance, MAKEINTRESOURCE (POPUP_MENUS32)) ;
  hMenuBar = LoadMenu (hInstance, MAKEINTRESOURCE (PVENGINE_MENU32)) ;
  hFileMenu = GetSubMenu (hMenuBar, 0) ;
  hEditMenu = GetSubMenu (hMenuBar, 1) ;
  hRenderMenu = GetSubMenu (hMenuBar, 2) ;
  hOptionsMenu = GetSubMenu (hMenuBar, 3) ;
  hToolsMenu = GetSubMenu (hMenuBar, 4) ;
  hHelpMenu = GetSubMenu (hMenuBar, 5) ;
  hOldRenderwinMenu = GetSubMenu (hPopupMenus, 2) ;
  hNewRenderwinMenu = GetSubMenu (hPopupMenus, 3) ;

  int n = find_menuitem(hOptionsMenu, "&Other Settings") ;
  assert(n != -1) ;
  hVidcapMenu = GetSubMenu(GetSubMenu(hOptionsMenu, n), 0) ;

  n = find_menuitem(hOptionsMenu, "GU&I-Extensions") ;
  assert(n != -1) ;
  hPluginsMenu = GetSubMenu(hOptionsMenu, n);

  if (!IsVista)
  {
    RemoveMenu (hRenderMenu, CM_RENDERPRIORITY_BACKGROUND, MF_BYCOMMAND);
    RemoveMenu (hPopupMenus, CM_RENDERPRIORITY_BACKGROUND, MF_BYCOMMAND);
  }

#if !POV_RAY_HAS_UPDATE_CHECK
  // remove update check related menu items
  n = find_menuitem(hOptionsMenu, "&Update Checks") ;
  assert(n != -1) ;
  RemoveMenu (hOptionsMenu, n, MF_BYPOSITION);
  RemoveMenu (hHelpMenu, CM_CHECKUPDATENOW, MF_BYCOMMAND);
#endif
}

void set_newuser_menu (HMENU hMenu, UINT ID, bool hide, bool separator)
{
  if (GetMenuItemID (hMenu, 0) != ID)
  {
    if (hide)
      return ;
    if (separator)
      InsertMenu (hMenu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, NULL) ;
    InsertMenu (hMenu, 0, MF_BYPOSITION, ID, "&Help On This Menu") ;
  }
  else
  {
    if (!hide)
      return ;
    DeleteMenu (hMenu, 0, MF_BYPOSITION) ;
    if (separator)
      DeleteMenu (hMenu, 0, MF_BYPOSITION) ;
  }
}

void set_newuser_menus (bool hide)
{
  set_newuser_menu (hFileMenu, CM_PANEFILEMENUHELP, hide, true) ;
  set_newuser_menu (hEditMenu, CM_PANEEDITMENUHELP, hide, true) ;
  set_newuser_menu (hRenderMenu, CM_RENDERMENUHELP, hide, true) ;
  set_newuser_menu (hOptionsMenu, CM_OPTIONSMENUHELP, hide, true) ;
  set_newuser_menu (hToolsMenu, CM_TOOLSMENUHELP, hide, false) ;
  set_newuser_menu (GetSubMenu (hPopupMenus, 1), CM_RENDERWINMENUHELP, hide, true) ;
  EditPassOnMessage (NULL, HIDE_NEWUSER_HELP_MESSAGE, hide, 0, NULL) ;
}

void clear_menu (HMENU hMenu)
{
  while (RemoveMenu (hMenu, 0, MF_BYPOSITION)) ;
}

void setup_menus (void)
{
  AppendMenu (hOptionsMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetOptionsMenu), "&Editor Window") ;

  // the Video Source menu is filled when it is opened (see build_video_source_menu), so
  // that the capture devices are not looked up at every start of the program.

  DrawMenuBar (main_window) ;
}

#ifdef RTR_SUPPORT

// the devices listed in the Video Source menu, in command id order
static std::vector<std::string> VideoSourceMenuNames ;

// fill the Video Source menu: the switch that lets scenes use video capture, then the
// devices present, with the chosen one ticked (the first if none is chosen or the chosen
// one is no longer present). called each time the menu is about to open.
void build_video_source_menu (void)
{
  clear_menu (hVidcapMenu) ;
  AppendMenu (hVidcapMenu, MF_STRING | (GetVideoCaptureAllowed () ? MF_CHECKED : MF_UNCHECKED), CM_ALLOWVIDEOCAPTURE, "&Allow scenes to use video capture") ;
  AppendMenu (hVidcapMenu, MF_SEPARATOR, 0, NULL) ;

  // the search is bounded (a hanging driver must not hold the menu); a device name that
  // occurs twice is listed once, and stands for the first device of that name
  std::vector<std::string> found ;
  bool searched = GetVideoSourceNames (found) ;
  VideoSourceMenuNames.clear () ;
  for (size_t i = 0 ; i < found.size () ; i++)
    if (std::find (VideoSourceMenuNames.begin (), VideoSourceMenuNames.end (), found [i]) == VideoSourceMenuNames.end ())
      VideoSourceMenuNames.push_back (found [i]) ;
  if (VideoSourceMenuNames.size () > CM_LASTVIDEOSOURCE - CM_FIRSTVIDEOSOURCE + 1)
    VideoSourceMenuNames.resize (CM_LASTVIDEOSOURCE - CM_FIRSTVIDEOSOURCE + 1) ;
  if (VideoSourceMenuNames.empty ())
  {
    AppendMenu (hVidcapMenu, MF_STRING | MF_GRAYED, CM_FIRSTVIDEOSOURCE, searched ? "(No video source available)" : "(device search failed)") ;
    return ;
  }

  std::string current (GetVideoSourceName ()) ;
  size_t checked = 0 ;
  for (size_t i = 0 ; i < VideoSourceMenuNames.size () ; i++)
  {
    if (VideoSourceMenuNames [i] == current)
      checked = i ;
    // a '&' in a device name must not become a mnemonic
    std::string text ;
    for (size_t j = 0 ; j < VideoSourceMenuNames [i].size () ; j++)
    {
      if (VideoSourceMenuNames [i] [j] == '&')
        text += '&' ;
      text += VideoSourceMenuNames [i] [j] ;
    }
    AppendMenu (hVidcapMenu, MF_STRING, CM_FIRSTVIDEOSOURCE + i, text.c_str ()) ;
  }
  CheckMenuRadioItem (hVidcapMenu, CM_FIRSTVIDEOSOURCE, CM_FIRSTVIDEOSOURCE + UINT (VideoSourceMenuNames.size ()) - 1, CM_FIRSTVIDEOSOURCE + UINT (checked), MF_BYCOMMAND) ;
}

// the device name of a Video Source menu item, or NULL
const char *get_video_source_menu_name (UINT id)
{
  if (id < CM_FIRSTVIDEOSOURCE || id - CM_FIRSTVIDEOSOURCE >= VideoSourceMenuNames.size ())
    return (NULL) ;
  return (VideoSourceMenuNames [id - CM_FIRSTVIDEOSOURCE].c_str ()) ;
}

#endif

// build the menu displayed when the message window is selected
void build_main_menu (HMENU hMenu)
{
  // at WM_CREATE the editor does not exist yet and has no menus: use the host's own File menu until it does
  HMENU editFileMenu = EditGetMenu (GetFileMenu) ;

  clear_menu (hMenu) ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) (editFileMenu != NULL ? editFileMenu : hFileMenu), "&File") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hEditMenu, "&Edit") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hRenderMenu, "&Render") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hOptionsMenu, "&Options") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hToolsMenu, "&Tools") ;
  if (EditGetMenu (GetWindowMenu) != NULL)
    AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetWindowMenu), "&Window") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hHelpMenu, "&Help") ;
  DrawMenuBar (main_window) ;
}

// build the menu displayed when an editor window is selected
void build_editor_menu (HMENU hMenu)
{
  clear_menu (hMenu) ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetFileMenu), "&File") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetEditMenu), "&Edit") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetSearchMenu), "Se&arch") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetTextMenu), "&Text") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetOptionsMenu), "E&ditor") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetInsertMenu), "&Insert") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hRenderMenu, "&Render") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hOptionsMenu, "&Options") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hToolsMenu, "Too&ls") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) EditGetMenu (GetWindowMenu), "&Window") ;
  AppendMenu (hMenu, MF_POPUP, (UINT_PTR) hHelpMenu, "&Help") ;
  DrawMenuBar (main_window) ;
}

}
