//******************************************************************************
///
/// @file windows/rtrsupport/rtrsupport.cpp
///
/// Video capture settings and per-frame hooks used by the POV-Ray for Windows GUI.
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
#include <tchar.h>

#include "pvengine.h"

#ifdef RTR_SUPPORT

#include <mutex>

#include "rtrvidcap.h"
#include "rtrsupport.h"
#include "vidcapask.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

// set by the GUI thread and read by the parser when a scene asks for video capture,
// hence the lock (the permission sees to that by itself).
static std::mutex VideoSourceMutex;
static std::string VideoSourceName;
CameraPermission TheCameraPermission;

bool GetVideoSourceNames(std::vector<std::string>& result)
{
  return ListVideoDevices(result);
}

void SetVideoSourceName(const char *Name)
{
  std::lock_guard<std::mutex> lock(VideoSourceMutex);
  VideoSourceName = Name != NULL ? Name : "";
}

std::string GetVideoSourceName(void)
{
  std::lock_guard<std::mutex> lock(VideoSourceMutex);
  return VideoSourceName;
}

void SetVideoCaptureAllowed(bool allowed)
{
  TheCameraPermission.Allow(allowed);
}

bool GetVideoCaptureAllowed(void)
{
  return TheCameraPermission.Allowed();
}

}

#endif
