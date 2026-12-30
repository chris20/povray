//******************************************************************************
///
/// @file windows/rtrsupport/rtrsupport.h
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

#ifndef __RTRSUPPORT_H__
#define __RTRSUPPORT_H__

#include <string>
#include <vector>

namespace povwin
{
  // the capture devices present (looked up afresh on each call; false if the search
  // failed or took too long) and the one chosen in the Video Source menu
  // ([RTR] VideoSource); empty means the first device found.
  bool GetVideoSourceNames(std::vector<std::string>& result);
  void SetVideoSourceName(const char *Name);
  std::string GetVideoSourceName(void);

  // the user's setting whether scenes may use video capture ([RTR] AllowVideoCapture, off by default);
  // for a single render it can be granted as well: see vidcapask.h
  void SetVideoCaptureAllowed(bool allowed);
  bool GetVideoCaptureAllowed(void);

  // called by the display for each finished RTR frame: copy the newest camera frame
  // into every double-buffered :vidcap: image (unless the renderer's frame barrier
  // does so).
  void NextFrame(void);

  // end of a render job: close the capture device and release it; the images keep
  // their last frame. `report` receives one line per device used.
  void StopVideoCapture(std::vector<std::string>& report);
}

#endif
