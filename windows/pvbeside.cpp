//******************************************************************************
///
/// @file windows/pvbeside.cpp
///
/// The windows that stay open beside the main window (see pvbeside.h).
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

#include "pvbeside.h"

namespace povwin
{

bool TypedAstray (const MSG *Message)
{
  static HWND at ;                                  // the control where the last thing typed was such a character
  char        name [16] ;
  UINT        key ;
  bool        taken ;

  if (Message == NULL)
    return (false) ;
  switch (Message->message)
  {
    case WM_CHAR :
         // (Enter, Tab and Esc come as characters below Space, and so does a letter with Ctrl)
         if (Message->wParam <= ' ')
           return (false) ;
         // (a list says that it takes characters, open or closed)
         if (GetClassName (Message->hwnd, name, sizeof (name)) != 0 && lstrcmpi (name, "ComboBox") == 0)
           taken = SendMessage (Message->hwnd, CB_GETDROPPEDSTATE, 0, 0) != 0 ;
         else
           taken = (SendMessage (Message->hwnd, WM_GETDLGCODE, 0, 0) & DLGC_WANTCHARS) != 0 ;
         at = taken ? NULL : Message->hwnd ;
         return (!taken) ;

    case WM_KEYDOWN :
         key = (UINT) Message->wParam ;
         if (key == VK_SPACE)
           return (at != NULL && at == Message->hwnd) ;
         // the keys that a text is typed with leave it at that
         if (key != VK_SHIFT && key != VK_CAPITAL && (MapVirtualKey (key, MAPVK_VK_TO_CHAR) & 0xffff) <= ' ')
           at = NULL ;
         return (false) ;

    case WM_SYSKEYDOWN :
    case WM_LBUTTONDOWN :
    case WM_RBUTTONDOWN :
    case WM_NCLBUTTONDOWN :
         at = NULL ;
         return (false) ;
  }
  return (false) ;
}

}
// end of namespace povwin
