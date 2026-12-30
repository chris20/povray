//******************************************************************************
///
/// @file windows/pvprefs.cpp
///
/// The windows with the program's settings (pvprefs.h).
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

#include <windows.h>

#include "pvcommands.h"
#include "pvprefs.h"
#include "resource.h"
#include "cmedit/options.h"

namespace povwin
{

extern HWND             main_window ;

static_assert (ppCount == CM_LASTPREFSPAGE - CM_FIRSTPREFSPAGE + 1 && ppTools == CM_PREFSTOOLS - CM_FIRSTPREFSPAGE,
               "the pages of the Preferences and the numbers of their entries") ;

// The settings of the editor have a window with pages, and those of a finished render and of the picture behind the text
// have windows of their own. A page whose settings have no window yet shows the first of the editor's.
void ShowPreferences (int Page)
{
  int page = OptionsPageGeneral ;

  switch (Page)
  {
    case ppLast :       page = -1 ; break ;
    case ppKeyboard :   page = OptionsPageKeys ; break ;
    case ppFiles :      page = OptionsPageFiles ; break ;
    case ppEditing :    page = OptionsPageEditing ; break ;
    case ppDisplay :    page = OptionsPageDisplay ; break ;
    case ppColors :     page = OptionsPageColours ; break ;
    case ppMacros :     page = OptionsPageMacros ; break ;
    case ppPrinting :   page = OptionsPagePrint ; break ;
    case ppMessages :   page = OptionsPageMessages ; break ;

    case ppRenderEnd :
         SendMessage (main_window, WM_COMMAND, CM_RENDERSOUNDS, 0) ;
         return ;

    case ppUnderlay :
         SendMessage (main_window, WM_COMMAND, CM_UNDERLAYSETTINGS, 0) ;
         return ;
  }
  ShowOptionsDialog (page) ;
}

}
