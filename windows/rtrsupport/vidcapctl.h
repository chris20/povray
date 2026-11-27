//******************************************************************************
///
/// @file windows/rtrsupport/vidcapctl.h
///
/// The control layer of video capture: what a ":vidcap:" image asks for, the
/// guard, which device the images of a render job share, and when frames are
/// copied into the images. It knows nothing of POV-Ray's image classes (the
/// adapter in vidcapimpl.cpp supplies a frame sink per image) nor of Media
/// Foundation, so that it can be tested on its own.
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

#ifndef __VIDCAPCTL_H__
#define __VIDCAPCTL_H__

#include <memory>
#include <mutex>
#include <string>

#include "rtrvidcap.h"

namespace povwin
{
  // how long a parse waits for the first frame it uses, plus this per skipped frame
  const unsigned int kFirstFrameTimeoutMs = 10000;
  const unsigned int kSkipFrameTimeoutMs = 150;
  // the most frames "skip-initial" may skip
  const unsigned int kMaxSkipInitial = 100;
  // a camera that has sent no frame for this long during a render is reported as stalled
  const double kStallSeconds = 2.0;

  // the options of a ":vidcap:" image
  struct CaptureOptions
  {
    enum GammaKind { kGammaDefault, kGammaSRGB, kGammaPower };

    CaptureOptions() : width(0), height(0), doubleBuffer(true), skipInitial(0), gammaKind(kGammaDefault), gamma(1.0f) {}

    unsigned int width;           // 0 x 0: a default size
    unsigned int height;
    bool doubleBuffer;
    unsigned int skipInitial;
    GammaKind gammaKind;          // the encoding of the camera's pixels
    float gamma;                  // for kGammaPower
  };

  // parse the text after ":vidcap", e.g. ":width=640:height=480:skip-initial=10".
  // throws std::runtime_error naming a bad or unknown option.
  void ParseCaptureOptions(const char *params, CaptureOptions& opts);

  // check the guard, then open the device or reuse the one already open, and wait for
  // the first frame. throws std::runtime_error with a message for the user.
  std::shared_ptr<VideoDevice> AcquireCaptureDevice(const CaptureOptions& opts);

  // one :vidcap: image of a scene, from registration until it is retired
  class CaptureImage;

  // register an image (copying the newest frame into it at once); `writer` must stay
  // valid until RetireCaptureImage() has returned.
  CaptureImage *RegisterCaptureImage(const std::shared_ptr<VideoDevice>& device, VideoFrameSink *writer, bool doubleBuffer);

  // take an image out of service and delete the record. the device stays open (parked)
  // for the next scene of the render job; StopVideoCapture() closes it.
  void RetireCaptureImage(CaptureImage *image);

  // called by the renderer at the end of each RTR frame while every render thread is
  // held: brings the images up to date, or skips this frame if the images are busy.
  void CaptureFrameBarrier(void);

#ifdef VIDCAP_HARNESS
  // lets the test harness make the images busy
  std::mutex& CaptureMutexForTesting(void);
#endif
}

#endif // __VIDCAPCTL_H__
