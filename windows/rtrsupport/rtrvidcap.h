//******************************************************************************
///
/// @file windows/rtrsupport/rtrvidcap.h
///
/// The two lower layers of video capture for the RTR subsystem:
///
///   - the device layer (vidcapdev.cpp): an open capture device read on a
///     thread of its own, with the rules for when a device may be opened and
///     how long anything may wait for it;
///   - the camera backend (vidcap.cpp, Windows Media Foundation): listing,
///     opening and reading cameras, called only from the device layer's threads.
///
/// Both use nothing but the standard library here, so that they can be built
/// and tested without POV-Ray and without Media Foundation.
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

#ifndef __VIDCAP_H__
#define __VIDCAP_H__

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace povwin
{
  //////////////////////////////////////////////////////////////////////////////
  // timing rules of the device layer (milliseconds)

  // the least time between releasing a camera and opening one again
  const unsigned int kReopenPauseMs = 3000;
  // how long an open waits for an earlier reader thread to finish
  const unsigned int kReaderWaitMs = 10000;
  // how long opening a camera may take
  const unsigned int kOpenTimeoutMs = 15000;
  // how long closing waits for the reader thread
  const unsigned int kCloseTimeoutMs = 2000;
  // how long listing the cameras may take
  const unsigned int kListTimeoutMs = 3000;
  // how long the program waits at exit for reader threads that are still running
  const unsigned int kExitReaderWaitMs = 5000;

  //////////////////////////////////////////////////////////////////////////////
  // device layer

  // receives frames: packed 8-bit R,G,B, top row first
  class VideoFrameSink
  {
  public:
    virtual ~VideoFrameSink() {}
    virtual void FrameArrived(const unsigned char *rgb, unsigned int width, unsigned int height) = 0;
  };

  // one open capture device, read continuously on a thread of its own until Close() is
  // called or the last reference is released. the most recent frame is kept, and stays
  // available after the device stops or is lost.
  class VideoDevice
  {
  public:
    virtual ~VideoDevice() {}

    virtual const std::string& GetName() const = 0;
    virtual unsigned int GetWidth() const = 0;
    virtual unsigned int GetHeight() const = 0;
    virtual unsigned long long GetFrameCount() const = 0;

    // wait until at least `count` frames have arrived; false on timeout or loss
    virtual bool WaitFrames(unsigned long long count, unsigned int timeoutMs) = 0;

    // if a frame newer than `seq` exists, pass it to `sink` (with the frame locked),
    // update `seq` and return true
    virtual bool CopyLatestFrame(unsigned long long& seq, VideoFrameSink& sink) = 0;

    // sinks called on the reader thread for each new frame
    virtual void AddSink(VideoFrameSink *sink) = 0;
    virtual void RemoveSink(VideoFrameSink *sink) = 0;

    // true (with a message for the user) once the device has stopped delivering frames
    // for a reason other than Close()
    virtual bool IsLost(std::string *reason) const = 0;

    // seconds since the last frame arrived (or since the device was opened)
    virtual double GetSecondsSinceLastFrame() const = 0;

    // stop the reader thread and release the device; idempotent. waits at most
    // kCloseTimeoutMs; returns false if the thread had to be left to finish on its own
    // (it then still counts as a live reader, see OpenVideoDevice()).
    virtual bool Close() = 0;
  };

  // whether the camera backend can be used on this system (if not, `reason` says why)
  bool VideoCaptureSupported(std::string *reason);

  // the names of the cameras present, in the order the backend reports them. waits at
  // most kListTimeoutMs; returns false if the search failed or took too long. only one
  // search runs at a time: while an earlier one is still running, returns false at once.
  bool ListVideoDevices(std::vector<std::string>& names);

  // open the camera of the given name (the first found if the name is empty or not
  // present) at the given native size (0 x 0 = a default) and start reading it.
  //   - waits up to kReaderWaitMs for any earlier reader thread to finish, else fails;
  //   - waits until kReopenPauseMs have passed since the last release;
  //   - gives the opening kOpenTimeoutMs.
  // if `cancel` becomes true during the waits, fails without opening anything.
  // throws std::runtime_error with a message for the user; nothing is left open then
  // (a reader thread that hangs in the backend finishes on its own).
  std::shared_ptr<VideoDevice> OpenVideoDevice(const std::string& name, unsigned int width, unsigned int height,
                                               const std::atomic<bool> *cancel = NULL);

  // wait up to `timeoutMs` until no reader thread is alive; false if one still is
  bool WaitForVideoReaders(unsigned int timeoutMs);

  // messages for the user that arise outside the GUI thread (a wait, a stall, a loss).
  // the GUI sets a notifier that hands them to its own thread; without one they are lost.
  typedef void (*VideoNotifier)(const std::string& message);
  void SetVideoNotifier(VideoNotifier notifier);
  void VideoNotify(const std::string& message);

  //////////////////////////////////////////////////////////////////////////////
  // camera backend; every function is called on a device-layer thread, between
  // CameraThreadBegin() and CameraThreadEnd()

  // one opened camera; destroying it releases the camera
  class CameraSession
  {
  public:
    virtual ~CameraSession() {}
    virtual const std::string& Name() const = 0;
    virtual unsigned int Width() const = 0;
    virtual unsigned int Height() const = 0;

    // block until the next frame and return it in `rgb` (packed R,G,B, top row first,
    // Width() x Height()). false if the camera is lost; `error` then says why.
    virtual bool ReadFrame(std::vector<unsigned char>& rgb, std::string& error) = 0;
  };

  bool CameraBackendPresent(std::string *reason);
  bool CameraThreadBegin(std::string& error);
  void CameraThreadEnd(void);
  bool EnumerateCameras(std::vector<std::string>& names);
  // NULL (with a message for the user in `error`) on failure
  CameraSession *OpenCamera(const std::string& name, unsigned int width, unsigned int height, std::string& error);
}

#endif // __VIDCAP_H__
