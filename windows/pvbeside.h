//******************************************************************************
///
/// @file windows/pvbeside.h
///
/// The windows that stay open beside the main window.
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


#ifndef POVRAY_WINDOWS_PVBESIDE_H
#define POVRAY_WINDOWS_PVBESIDE_H

#include <windows.h>

namespace povwin
{

// The file queue and the settings of the picture behind the text stay open beside the main window while the user works
// there. Each is a dialog without a message loop of its own: the main loop gives it its messages (FileQueueMessage,
// UnderlayWindowMessage). What is here holds for both.

// Whether a message is part of a text that is typed where nothing takes text, and is to be ignored. The dialog manager
// would take each letter for that of a label: who has used such a window with the mouse, and then types on for the
// scene, would press its buttons and change its settings. That is every character without Alt or Ctrl; and after one
// also Space, which else presses the button that has the keyboard, until another key or a click shows that the user
// means the window. A field, a list box and a list that has dropped down take what is typed. A closed list does not: a
// letter would choose another of its rows at once.
bool TypedAstray (const MSG *Message) ;

}
// end of namespace povwin

#endif
