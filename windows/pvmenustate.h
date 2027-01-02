//******************************************************************************
///
/// @file windows/pvmenustate.h
///
/// What the entries of the menu bar that belong to the program can do at a moment,
/// worked out from the facts of that moment. pvmenu.cpp gathers the facts whenever a
/// menu opens or a key asks for its entry's state. The entries that act on a file have
/// their states from the editor (cmedit/menusupport.cpp), and the ticks of settings
/// are set where the setting is changed. No window, so that the tests can use it.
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

#ifndef POVRAY_WINDOWS_PVMENUSTATE_H
#define POVRAY_WINDOWS_PVMENUSTATE_H

#include <string>
#include <vector>

namespace povwin
{

struct MenuFacts
{
  bool Failed = false ;             // the render engine has shut down after an error: nothing renders any more
  bool Rendering = false ;          // a render has been started and has not ended
  bool Stopping = false ;           // it has been told to end
  bool Pausable = false ;           // it can be paused, or is
  bool Paused = false ;
  bool ToRender = false ;           // there is something that Start Rendering would render
  bool SceneInFront = false ;       // it is a file that has a name, so that an earlier render of it can be unfinished
  bool RenderWindow = false ;       // there is a render window, shown or not
  bool RenderWindowShown = false ;
  bool FinishedPicture = false ;    // the render window has a picture, and no render is changing it
  bool Messages = false ;           // the message pane has text
  bool Toolbar = false ;            // the toolbar could be made
  bool ToolbarShown = false ;
  bool TrayIcon = false ;           // the main window may go to an icon beside the clock
  bool PeekPossible = false ;       // there is a picture that can be shown in place of the text
  bool SampleScenes = false ;       // the scenes that came with the program are there
  bool LastPicture = false ;        // the file of the last picture is known
  bool SmoothPair = false ;         // the chosen size is there with smooth edges and without
  bool Smooth = false ;             // chosen is the one with smooth edges
  bool UpdateCheck = false ;        // the program can ask for a newer version
} ;

struct MenuEntryState
{
  int  Id ;
  bool Enabled ;
  bool Checked ;
} ;

std::vector<MenuEntryState> MenuStates (const MenuFacts& Facts) ;

// Why nothing can be rendered, for the status line when the key of Start Rendering is pressed. Empty if it can, and while a
// render runs, which can be seen.
std::string WhyNoRender (const MenuFacts& Facts) ;

// The full name of the last picture, from what the settings keep of its render: the name, which can be without a folder, and
// the folder that was the current one. Empty if there is no picture, or if nobody can say where it is.
std::string LastPicture (const std::string& Name, const std::string& CurrentDirectory) ;

// The folder of the scenes that came with the program, below the one with its documents (which ends with a backslash).
// Empty if there is none.
std::string SampleScenes (const std::string& Documents) ;

}

#endif
