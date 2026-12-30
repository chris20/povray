//******************************************************************************
///
/// @file windows/rtrsupport/vidcapask.h
///
/// Whether a scene may use the camera, and whether the user is to be asked about
/// it. Nothing of POV-Ray or Windows in it, so that the tests can use it.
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

#ifndef POVRAY_WINDOWS_VIDCAPASK_H
#define POVRAY_WINDOWS_VIDCAPASK_H

#include <atomic>

namespace povwin
{

// A scene may use the camera when the user has allowed that for good (the setting), or for this one render. The scene
// asks while it is parsed, on the parser's thread, where nobody can be asked: the answer is yes or no at once, and a no
// ends the render with an error. It is remembered, so that the program can ask the user when the render has ended, and
// render the scene again after a yes.
class CameraPermission
{
  public:
    CameraPermission (void) : m_Allowed (false), m_ThisRender (false), m_Refused (false) {}

    // the user's setting
    void Allow (bool Allowed) { m_Allowed = Allowed ; }
    bool Allowed (void) const { return (m_Allowed) ; }

    // A render starts. Granted: the user has just said yes for this one; it holds for no other.
    void RenderStarts (bool Granted) { m_ThisRender = Granted ; m_Refused = false ; }

    // The scene wants to use the camera: whether it may.
    bool SceneAsks (void)
    {
      if (m_Allowed || m_ThisRender)
        return (true) ;
      m_Refused = true ;
      return (false) ;
    }

    // The render has ended: whether to ask the user. Not after a render that went well, or that the user has stopped, nor
    // when nobody is there to answer.
    bool AskUser (bool Succeeded, bool Stopped, bool Unattended) const { return (m_Refused && !Succeeded && !Stopped && !Unattended) ; }

  private:
    std::atomic<bool>   m_Allowed ;
    std::atomic<bool>   m_ThisRender ;
    std::atomic<bool>   m_Refused ;
} ;

extern CameraPermission TheCameraPermission ;   // the program's (rtrsupport.cpp)

}

#endif // POVRAY_WINDOWS_VIDCAPASK_H
