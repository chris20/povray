//******************************************************************************
///
/// @file tests/windows/test_camera.cpp
///
/// Tests of the permission to use the camera (windows/rtrsupport/vidcapask.h).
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

#include "rtrsupport/vidcapask.h"

#include "check.h"

// The rule (vidcapask.h): a scene may use the camera when the user's setting allows it, or when the user has said yes for
// this very render. A scene that was refused makes the program ask, once its render has failed. No camera here.

using namespace povwin ;

TEST_GROUP (CameraSetting)
{
  CameraPermission      p ;

  // off until the user allows it
  CHECK (!p.Allowed ()) ;
  p.RenderStarts (false) ;
  CHECK (!p.SceneAsks ()) ;

  p.Allow (true) ;
  CHECK (p.Allowed ()) ;
  p.RenderStarts (false) ;
  CHECK (p.SceneAsks ()) ;
  CHECK (p.SceneAsks ()) ;                              // as often as the scene wants it
  p.RenderStarts (false) ;
  CHECK (p.SceneAsks ()) ;                              // and in every render

  p.Allow (false) ;
  CHECK (!p.Allowed ()) ;
  CHECK (!p.SceneAsks ()) ;                             // at once, also in a render that goes on (the frames of an animation)
}

TEST_GROUP (CameraThisRender)
{
  CameraPermission      p ;

  // a yes for one render: all of it, but not the next one, and the setting stays as it was
  p.RenderStarts (true) ;
  CHECK (p.SceneAsks ()) ;
  CHECK (p.SceneAsks ()) ;
  CHECK (!p.Allowed ()) ;
  p.RenderStarts (false) ;
  CHECK (!p.SceneAsks ()) ;

  // the same when that render never asked for it
  p.RenderStarts (true) ;
  p.RenderStarts (false) ;
  CHECK (!p.SceneAsks ()) ;
}

TEST_GROUP (CameraQuestion)
{
  CameraPermission      p ;

  // no camera in the scene: nothing to ask, however the render ended
  p.RenderStarts (false) ;
  CHECK (!p.AskUser (true, false, false)) ;
  CHECK (!p.AskUser (false, false, false)) ;

  // refused: ask, unless the user has stopped the render or nobody is there
  CHECK (!p.SceneAsks ()) ;
  CHECK (p.AskUser (false, false, false)) ;
  CHECK (!p.AskUser (false, true, false)) ;
  CHECK (!p.AskUser (false, false, true)) ;
  CHECK (!p.AskUser (true, false, false)) ;             // (a render that went well did not miss it)

  // the next render begins with a clean sheet
  p.RenderStarts (false) ;
  CHECK (!p.AskUser (false, false, false)) ;

  // allowed for this render or for good: a render that fails for another reason brings no question
  p.RenderStarts (true) ;
  CHECK (p.SceneAsks ()) ;
  CHECK (!p.AskUser (false, false, false)) ;
  p.Allow (true) ;
  p.RenderStarts (false) ;
  CHECK (p.SceneAsks ()) ;
  CHECK (!p.AskUser (false, false, false)) ;

  // refused, and the user has allowed it in the settings in the meantime: the render failed all the same, and the
  // question is still the way to have it rendered again
  p.Allow (false) ;
  p.RenderStarts (false) ;
  CHECK (!p.SceneAsks ()) ;
  p.Allow (true) ;
  CHECK (p.AskUser (false, false, false)) ;
}
