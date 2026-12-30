//******************************************************************************
///
/// @file windows/pvprefsparts.cpp
///
/// The lists with their buttons on the pages of the Preferences.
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

#define POVWIN_FILE
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <commctrl.h>
#include <string.h>

#include <string>
#include <vector>

#include "pvengine.h"
#include "resource.h"
#include "pvguiext.h"
#include "pvprefsparts.h"
#include "cmedit/options.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

namespace
{

// ---- lists with columns ------------------------------------------------------------------------------------------------

struct Column
{
  const char            *Title ;
  int                   Percent ;                   // of the width of the list
} ;

void AddColumns (HWND list, const Column *columns, int count)
{
  RECT                  r ;

  // (what is cut off at the end of a column appears under the mouse)
  ListView_SetExtendedListViewStyle (list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP | LVS_EX_INFOTIP) ;
  GetClientRect (list, &r) ;
  for (int c = 0 ; c < count ; c++)
  {
    LVCOLUMN column ;
    memset (&column, 0, sizeof (column)) ;
    column.mask = LVCF_TEXT | LVCF_WIDTH ;
    column.pszText = (LPSTR) columns [c].Title ;
    column.cx = r.right * columns [c].Percent / 100 ;
    ListView_InsertColumn (list, c, &column) ;
  }
}

void AddLine (HWND list, const std::vector<std::string>& texts)
{
  LVITEM                item ;

  memset (&item, 0, sizeof (item)) ;
  item.mask = LVIF_TEXT ;
  item.iItem = ListView_GetItemCount (list) ;
  item.pszText = (LPSTR) texts [0].c_str () ;
  item.iItem = ListView_InsertItem (list, &item) ;
  for (int c = 1 ; c < (int) texts.size () ; c++)
    ListView_SetItemText (list, item.iItem, c, (LPSTR) texts [c].c_str ()) ;
}

// ---- the extensions ----------------------------------------------------------------------------------------------------

// They are loaded once, when the program starts.
INT_PTR CALLBACK ExtensionsProc (HWND hDlg, UINT message, WPARAM, LPARAM)
{
  static const Column columns [] = { { "Extension", 36 }, { "Author", 24 }, { "File", 40 } } ;
  HWND list ;

  if (message != WM_INITDIALOG)
    return (FALSE) ;
  list = GetDlgItem (hDlg, IDC_PART_LIST) ;
  AddColumns (list, columns, 3) ;
  for (const LoadedExtension& extension : LoadedExtensions ())
    AddLine (list, { extension.Name, extension.Author, extension.File }) ;
  if (ListView_GetItemCount (list) == 0)
    AddLine (list, { "(none)" }) ;
  return (FALSE) ;
}

}

HWND PreferencesPart (int Dialog, HWND Parent)
{
  switch (Dialog)
  {
    case IDD_PREFSEXTENSIONS :
         return (CreateDialogParam (hInstance, MAKEINTRESOURCE (Dialog), Parent, ExtensionsProc, 0)) ;

    default :
         return (OptionsCreatePart (Dialog, Parent)) ;
  }
}

}
