//******************************************************************************
///
/// @file windows/pvmenustate.cpp
///
/// The states of the menu entries that belong to the program (pvmenustate.h).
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

#include "pvmenustate.h"

#include "pvcommands.h"
#include "resource.h"

namespace povwin
{

std::vector<MenuEntryState> MenuStates (const MenuFacts& Facts)
{
  const bool idle = !Facts.Rendering ;
  const bool canRender = idle && !Facts.Failed ;
  const bool runs = Facts.Rendering && !Facts.Failed ;

  return (std::vector<MenuEntryState>
  {
    { CM_OPENPICTURE,         idle,                               false },
    { CM_SAMPLESCENE,         Facts.SampleScenes,                 false },
    { CM_SHOWLASTPICTURE,     Facts.LastPicture,                  false },

    { CM_CLEARMESSAGES,       Facts.Messages,                     false },
    { CM_DUMPPANE,            Facts.Messages,                     false },
    { CM_USETOOLBAR,          Facts.Toolbar,                      Facts.Toolbar && Facts.ToolbarShown },
    { CM_RENDERPEEK,          Facts.PeekPossible,                 false },

    { CM_STARTRENDER,         canRender && Facts.ToRender,        false },
    { CM_RENDERSLEEP,         runs && Facts.Pausable,             runs && Facts.Paused },
    { CM_STOPRENDER,          runs && !Facts.Stopping,            false },
    { CM_CONTINUERENDER,      canRender && Facts.SceneInFront,    false },
    { CM_SMOOTHEDGES,         Facts.SmoothPair,                   Facts.Smooth },
    { CM_MORESIZES,           idle,                               false },
    { CM_COMMANDLINE,         idle,                               false },
    { CM_SELECTAREA,          canRender && Facts.FinishedPicture, false },
    { CM_ANIMATION,           idle,                               false },
    { CM_SOURCEFILE,          canRender,                          false },
    { CM_RENDERTHREADCOUNT,   idle,                               false },

    { CM_BENCHMARK,           canRender,                          false },
    { CM_BENCHMARKONETHREAD,  canRender,                          false },
    { CM_RENDERINSERT,        canRender,                          false },

    { CM_RENDERWINDOW,        Facts.RenderWindow,                 Facts.RenderWindow && Facts.RenderWindowShown },
    { CM_SHOWMAINWINDOW,      Facts.TrayIcon,                     false },

    { CM_CHECKUPDATENOW,      Facts.UpdateCheck,                  false },
    { CM_DEMO,                canRender,                          false },
  }) ;
}

std::string WhyNoRender (const MenuFacts& Facts)
{
  if (Facts.Rendering)
    return (std::string ()) ;
  if (Facts.Failed)
    return ("The render engine has shut down after an error. Please start POV-Ray again.") ;
  return (Facts.ToRender ? "" : "There is nothing to render on this tab.") ;
}

std::string LastPicture (const std::string& Name, const std::string& CurrentDirectory)
{
  if (Name.empty () || Name [0] == '\\' || Name [0] == '/' || (Name.size () > 1 && Name [1] == ':'))
    return (Name) ;
  if (CurrentDirectory.empty ())
    return (std::string ()) ;
  return (CurrentDirectory + (CurrentDirectory.back () == '\\' ? "" : "\\") + Name) ;
}

std::string SampleScenes (const std::string& Documents)
{
  const std::string folder = Documents + "scenes" ;
  const DWORD       kind = Documents.empty () ? INVALID_FILE_ATTRIBUTES : GetFileAttributesA (folder.c_str ()) ;

  return (kind != INVALID_FILE_ATTRIBUTES && (kind & FILE_ATTRIBUTE_DIRECTORY) != 0 ? folder : std::string ()) ;
}

}
