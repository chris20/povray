//******************************************************************************
///
/// @file windows/rtrsupport/vidcapctl.cpp
///
/// The control layer of video capture (see vidcapctl.h).
///
/// The device is opened once per render job: when the last image of a scene is
/// destroyed (between the frames of an animation, say) the device is parked,
/// still open, and the next scene's images reuse it if they ask for the same
/// camera and size. It is closed when the render job ends (StopVideoCapture).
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

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "vidcapctl.h"
#include "vidcapask.h"
#include "rtrsupport.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

class CaptureImage
{
public:
  CaptureImage(const std::shared_ptr<VideoDevice>& device, VideoFrameSink *writer, bool doubleBuffer) :
    device(device), writer(writer), doubleBuffer(doubleBuffer), seq(0) {}

  // copy the newest frame into the image, if there is a newer one
  void Update(void)
  {
    if (device)
      device->CopyLatestFrame(seq, *writer);
  }

  std::shared_ptr<VideoDevice> device;    // empty once the render job has ended
  VideoFrameSink *writer;
  bool doubleBuffer;
  unsigned long long seq;
};

namespace
{

// guards everything below. lock order: CaptureMutex before a device's own lock. nothing
// that waits for a device thread (closing a device) is done while holding it.
std::mutex CaptureMutex;

std::vector<CaptureImage *> Images;           // the images of the current scene
std::shared_ptr<VideoDevice> CurrentDevice;   // open for the render job, in use or parked
std::string CurrentName;                      // what it was opened for
unsigned int CurrentWidth = 0;
unsigned int CurrentHeight = 0;
bool StallNoted = false;                      // the user has been told it stalled
bool LossNoted = false;                       // ... or that it was lost
std::vector<std::string> Report;              // lines for devices already closed

// serialises AcquireCaptureDevice(), so that two images never open a device twice
std::mutex OpenMutex;

// set by StopVideoCapture() (the render job has ended), cleared when an image asks for
// the camera again; an open that the stop overtakes is cancelled or closed at once
std::atomic<bool> JobEnded(false);

// set once the renderer calls the frame barrier; NextFrame() then leaves the updates to it
std::atomic<bool> BarrierSeen(false);

std::string ReportLine(const VideoDevice& device)
{
  char buf[512];
  sprintf_s(buf, "Video capture: '%s' at %ux%u: %llu frames received.",
            device.GetName().c_str(), device.GetWidth(), device.GetHeight(), device.GetFrameCount());
  return buf;
}

// tell the user once when the camera stalls, once when it resumes, and once if it is lost
// (called with CaptureMutex held, once per RTR frame)
void CheckDevice(void)
{
  if (!CurrentDevice || Images.empty())
    return;
  std::string reason;
  if (CurrentDevice->IsLost(&reason))
  {
    if (!LossNoted)
    {
      LossNoted = true;
      VideoNotify(reason);
    }
    return;
  }
  double idle = CurrentDevice->GetSecondsSinceLastFrame();
  if (!StallNoted && idle >= kStallSeconds)
  {
    char buf[256];
    sprintf_s(buf, "Video capture: the camera has sent no frame for %.0f seconds; the last frame is kept.", idle);
    StallNoted = true;
    VideoNotify(buf);
  }
  else if (StallNoted && idle < kStallSeconds)
  {
    StallNoted = false;
    VideoNotify("Video capture: the camera is sending frames again.");
  }
}

void UpdateImages(void)
{
  CheckDevice();
  for (size_t i = 0; i < Images.size(); i++)
    Images[i]->Update();
}

std::string Lower(const std::string& s)
{
  std::string result(s);
  for (size_t i = 0; i < result.size(); i++)
    result[i] = (char) tolower((unsigned char) result[i]);
  return result;
}

std::string Trim(const std::string& s)
{
  size_t first = s.find_first_not_of(" \t");
  if (first == std::string::npos)
    return std::string();
  return s.substr(first, s.find_last_not_of(" \t") - first + 1);
}

void BadValue(const std::string& key, const std::string& value, const std::string& expected)
{
  throw std::runtime_error("Video capture: bad value '" + value + "' for option '" + key + "' (expected " + expected + ").");
}

unsigned int ParseWhole(const std::string& key, const std::string& value, unsigned int low, unsigned int high)
{
  char *end = NULL;
  unsigned long n = value.empty() || !isdigit((unsigned char) value[0]) ? 0 : strtoul(value.c_str(), &end, 10);
  if (end == NULL || *end != '\0' || n < low || n > high)
    BadValue(key, value, "a whole number from " + std::to_string(low) + " to " + std::to_string(high));
  return (unsigned int) n;
}

} // end of anonymous namespace

void ParseCaptureOptions(const char *params, CaptureOptions& opts)
{
  std::string all(params != NULL ? params : "");
  size_t pos = 0;
  while (pos < all.size())
  {
    size_t end = all.find(':', pos);
    if (end == std::string::npos)
      end = all.size();
    std::string item(Trim(all.substr(pos, end - pos)));
    pos = end + 1;
    if (item.empty())
      continue;
    size_t eq = item.find('=');
    std::string key(Lower(Trim(item.substr(0, eq))));
    std::string value(eq == std::string::npos ? std::string() : Trim(item.substr(eq + 1)));

    if (key == "width")
      opts.width = ParseWhole(key, value, 1, 16384);
    else if (key == "height")
      opts.height = ParseWhole(key, value, 1, 16384);
    else if (key == "skip-initial")
      opts.skipInitial = ParseWhole(key, value, 0, kMaxSkipInitial);
    else if (key == "double-buffer")
    {
      std::string v(Lower(value));
      if (v.empty() || v == "on" || v == "true" || v == "yes" || v == "1")
        opts.doubleBuffer = true;
      else if (v == "off" || v == "false" || v == "no" || v == "0")
        opts.doubleBuffer = false;
      else
        BadValue(key, value, "on or off");
    }
    else if (key == "gamma")
    {
      // the encoding of the camera's pixels, as for an image file: "srgb" or a power
      if (Lower(value) == "srgb")
        opts.gammaKind = CaptureOptions::kGammaSRGB;
      else
      {
        char *endp = NULL;
        double g = value.empty() ? 0.0 : strtod(value.c_str(), &endp);
        if (endp == NULL || *endp != '\0' || !(g > 0.0 && g <= 10.0))
          BadValue(key, value, "srgb or a number above 0 and up to 10");
        opts.gammaKind = CaptureOptions::kGammaPower;
        opts.gamma = float(g);
      }
    }
    else
      throw std::runtime_error("Video capture: unknown option '" + item + "'; the options are width, height, "
                               "double-buffer, skip-initial and gamma.");
  }
  if ((opts.width == 0) != (opts.height == 0))
    throw std::runtime_error("Video capture: give both width and height, or neither.");
}

std::shared_ptr<VideoDevice> AcquireCaptureDevice(const CaptureOptions& opts)
{
  // scenes may switch the camera on only if the user has allowed it (after a no the program asks the user, once the
  // render has ended)
  if (!TheCameraPermission.SceneAsks())
    throw std::runtime_error("This scene uses the camera (\":vidcap:\"), and scenes may not do that at present. "
                             "You can allow it under Options > Scene Permissions "
                             "(AllowVideoCapture in the [RTR] section of pvengine.ini).");
  std::string reason;
  if (!VideoCaptureSupported(&reason))
    throw std::runtime_error(reason);

  std::lock_guard<std::mutex> openLock(OpenMutex);
  // a new image starts (or continues) a render job; a StopVideoCapture() from here on
  // ends it, and a device opened meanwhile must not outlive it
  JobEnded = false;
  std::string name(GetVideoSourceName());
  std::shared_ptr<VideoDevice> device;
  std::shared_ptr<VideoDevice> unwanted;
  {
    std::lock_guard<std::mutex> lock(CaptureMutex);
    if (CurrentDevice)
    {
      bool sameSize = opts.width == CurrentDevice->GetWidth() && opts.height == CurrentDevice->GetHeight();
      if (!Images.empty())
      {
        // another image of this scene has it: share it
        if (opts.width != 0 && !sameSize)
          throw std::runtime_error("Video capture: the camera is already in use by another \":vidcap:\" image of this scene at " +
                                   std::to_string(CurrentDevice->GetWidth()) + "x" + std::to_string(CurrentDevice->GetHeight()) +
                                   "; all of them must use the same size.");
        device = CurrentDevice;
      }
      else if (name == CurrentName && (sameSize || (opts.width == 0 && CurrentWidth == 0)) && !CurrentDevice->IsLost(NULL))
        device = CurrentDevice; // parked by the previous scene of this render job
      else
      {
        Report.push_back(ReportLine(*CurrentDevice));
        unwanted.swap(CurrentDevice);
      }
    }
  }
  if (unwanted)
  {
    unwanted->Close();
    unwanted.reset();
  }

  unsigned long long wanted = 1;
  if (!device)
  {
    // a stop during the waits before the open cancels it
    device = OpenVideoDevice(name, opts.width, opts.height, &JobEnded);
    bool ended;
    {
      // published only if the job has not been stopped while the device was opening;
      // StopVideoCapture() sets JobEnded under the same lock, so it cannot slip between
      std::lock_guard<std::mutex> lock(CaptureMutex);
      ended = JobEnded;
      if (!ended)
      {
        CurrentDevice = device;
        CurrentName = name;
        CurrentWidth = opts.width;
        CurrentHeight = opts.height;
        StallNoted = LossNoted = false;
      }
    }
    if (ended)
    {
      device->Close();
      throw std::runtime_error("Video capture: the render was stopped while the camera was being opened.");
    }
    // a camera's first frames are often dark while its exposure settles
    wanted = opts.skipInitial + 1ULL;
  }

  // the first-frame wait allows for the frames to be skipped, at down to about 7 per second
  unsigned int timeoutMs = kFirstFrameTimeoutMs + opts.skipInitial * kSkipFrameTimeoutMs;
  if (!device->WaitFrames(wanted, timeoutMs))
  {
    if (!device->IsLost(&reason))
      reason = "Video capture: the camera '" + device->GetName() + "' delivered no frame within " +
               std::to_string((timeoutMs + 999) / 1000) + " seconds.";
    bool unused = false;
    {
      std::lock_guard<std::mutex> lock(CaptureMutex);
      unused = Images.empty();
      if (unused && CurrentDevice == device)
        CurrentDevice.reset();
    }
    if (unused)
      device->Close();
    throw std::runtime_error(reason);
  }
  return device;
}

CaptureImage *RegisterCaptureImage(const std::shared_ptr<VideoDevice>& device, VideoFrameSink *writer, bool doubleBuffer)
{
  std::unique_ptr<CaptureImage> image(new CaptureImage(device, writer, doubleBuffer));
  std::lock_guard<std::mutex> lock(CaptureMutex);
  Images.reserve(Images.size() + 1); // the only step that may throw comes first
  image->Update();
  if (!doubleBuffer)
    device->AddSink(writer);
  Images.push_back(image.get());
  return image.release();
}

void RetireCaptureImage(CaptureImage *image)
{
  if (image == NULL)
    return;
  std::shared_ptr<VideoDevice> drop; // released after the lock (it may be the last reference)
  {
    std::lock_guard<std::mutex> lock(CaptureMutex);
    Images.erase(std::remove(Images.begin(), Images.end(), image), Images.end());
    if (image->device && !image->doubleBuffer)
      image->device->RemoveSink(image->writer);
    drop.swap(image->device);
  }
  delete image;
}

void CaptureFrameBarrier(void)
{
  BarrierSeen = true;
  try
  {
    // the render threads are held while this runs: never wait for the lock
    std::unique_lock<std::mutex> lock(CaptureMutex, std::try_to_lock);
    if (lock.owns_lock())
      UpdateImages();
  }
  catch (std::exception&)
  {
    // the render threads must be released whatever happens here
  }
}

void NextFrame(void)
{
  if (BarrierSeen)
    return;
  std::lock_guard<std::mutex> lock(CaptureMutex);
  UpdateImages();
}

void StopVideoCapture(std::vector<std::string>& report)
{
  std::shared_ptr<VideoDevice> device;
  {
    std::lock_guard<std::mutex> lock(CaptureMutex);
    JobEnded = true;
    // images still alive keep their last frame but are no longer updated
    for (size_t i = 0; i < Images.size(); i++)
    {
      if (Images[i]->device && !Images[i]->doubleBuffer)
        Images[i]->device->RemoveSink(Images[i]->writer);
      Images[i]->device.reset();
    }
    report.insert(report.end(), Report.begin(), Report.end());
    Report.clear();
    if (CurrentDevice)
      report.push_back(ReportLine(*CurrentDevice));
    device.swap(CurrentDevice);
  }
  if (device)
    device->Close();
}

#ifdef VIDCAP_HARNESS
std::mutex& CaptureMutexForTesting(void)
{
  return CaptureMutex;
}
#endif

}
