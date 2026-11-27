//******************************************************************************
///
/// @file windows/rtrsupport/vidcapimpl.cpp
///
/// The POV-Ray side of the :vidcap: image source: creates the image that a
/// camera fills and hands it to the control layer (vidcapctl.cpp).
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

#include <memory>
#include <stdexcept>

#include "rtrsupport.h"
#include "syspovimage.h"
#include "vidcapctl.h"
#include "base/image/colourspace.h"

// this must be the last file included
#include "syspovdebug.h"

namespace pov
{

using namespace povwin;
using namespace pov_base;

// one :vidcap: image: writes camera frames into the image the renderer reads. the
// renderer may be reading meanwhile; it only ever sees whole pixel values.
class WinCapture : public VideoFrameSink
{
public:
  WinCapture(Image *image) : m_Image(image), m_Handle(NULL) {}

  void FrameArrived(const unsigned char *rgb, unsigned int width, unsigned int height)
  {
    if (width != m_Image->GetWidth() || height != m_Image->GetHeight())
      return;
    for (unsigned int y = 0; y < height; y++)
      for (unsigned int x = 0; x < width; x++, rgb += 3)
        m_Image->SetRGBValue(x, y, (unsigned int) rgb[0], (unsigned int) rgb[1], (unsigned int) rgb[2]);
  }

  Image *m_Image;
  CaptureImage *m_Handle;
};

VideoCaptureImpl::VideoCaptureImpl() : m_Capture(NULL)
{
}

VideoCaptureImpl::~VideoCaptureImpl()
{
  if (m_Capture == NULL)
    return;
  // after this no thread writes into the image any more
  RetireCaptureImage(m_Capture->m_Handle);
  delete m_Capture;
  m_Capture = NULL;
}

// called by the parser for an image given as sys ":vidcap:...". errors are thrown as
// std::runtime_error, which the parser reports as a parse error with the message.
Image *VideoCaptureImpl::Init(const char *params, Image::ReadOptions& options, bool doubleBuffer)
{
  CaptureOptions opts;
  opts.doubleBuffer = doubleBuffer;
  ParseCaptureOptions(params, opts);
  std::shared_ptr<VideoDevice> device(AcquireCaptureDevice(opts));

  // the camera's pixels are gamma-encoded like those of an image file: sRGB unless the
  // "gamma" option or the image's own gamma keyword says otherwise
  SimpleGammaCurvePtr encoding;
  if (options.gammaOverride && options.defaultGamma)
    encoding = options.defaultGamma;
  else if (opts.gammaKind == CaptureOptions::kGammaSRGB)
    encoding = SRGBGammaCurve::Get();
  else if (opts.gammaKind == CaptureOptions::kGammaPower)
    encoding = PowerLawGammaCurve::GetByDecodingGamma(opts.gamma);
  else if (options.defaultGamma)
    encoding = options.defaultGamma;
  else
    encoding = SRGBGammaCurve::Get();
  GammaCurvePtr gamma;
  if (options.gammacorrect)
    gamma = TranscodingGammaCurve::Get(options.workingGamma, encoding);

  // the decoding is left to the image, as the file readers do, so the camera's bytes are
  // stored unchanged. a new RGB_Gamma8 image has a neutral curve and a maximum of 255,
  // and then always takes the curve over.
  std::unique_ptr<Image> image(Image::Create(device->GetWidth(), device->GetHeight(),
                                             GammaCurve::IsNeutral(gamma) ? Image::RGB_Int8 : Image::RGB_Gamma8));
  if (!GammaCurve::IsNeutral(gamma) && !image->TryDeferDecoding(gamma, 255))
    throw std::runtime_error("Video capture: the image could not take the camera's gamma curve.");

  std::unique_ptr<WinCapture> capture(new WinCapture(image.get()));
  capture->m_Handle = RegisterCaptureImage(device, capture.get(), opts.doubleBuffer);
  m_Capture = capture.release();
  return image.release();
}

#ifdef POV_VIDCAP_FRAME_BARRIER

void VideoCaptureImpl::FrameBarrier()
{
  CaptureFrameBarrier();
}

#endif

} // end of namespace pov

#endif
