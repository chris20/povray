//******************************************************************************
///
/// @file windows/rtrsupport/vidcapdev.cpp
///
/// The device layer of video capture: each open device is read on a thread of
/// its own through the camera backend, and every wait is bounded. Camera drivers
/// can hang or fail when a device is opened again too soon, or while an earlier
/// reader still holds it, so this layer leaves a pause after each release and
/// never opens while an earlier reader thread is alive.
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
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>

#include "rtrvidcap.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

namespace
{

typedef std::chrono::steady_clock Clock;
typedef std::chrono::milliseconds Ms;

// the reader threads alive, and when a camera was last released
std::mutex ReaderMutex;
std::condition_variable ReaderCond;
int LiveReaders = 0;
bool Released = false;
Clock::time_point LastRelease;

std::atomic<VideoNotifier> Notifier(NULL);

void ReaderStarting(void)
{
  std::lock_guard<std::mutex> lock(ReaderMutex);
  LiveReaders++;
}

// called when a reader thread has released its camera (or never got one)
void ReaderFinished(void)
{
  std::lock_guard<std::mutex> lock(ReaderMutex);
  LiveReaders--;
  Released = true;
  LastRelease = Clock::now();
  ReaderCond.notify_all();
}

// what a device object and its reader thread share. the thread holds a reference of its
// own, so that a thread that does not finish in time can be left to finish alone.
struct CaptureState
{
  enum Phase { kOpening, kRunning, kEnded };

  CaptureState() : phase(kOpening), lost(false), stop(false), threadDone(false), width(0), height(0), frameCount(0) {}

  std::mutex mutex;
  std::condition_variable cond;
  Phase phase;
  std::string openError;
  bool lost;
  std::string lostReason;
  std::atomic<bool> stop;
  bool threadDone;

  // fixed once phase is kRunning
  std::string name;
  unsigned int width;
  unsigned int height;

  // the latest frame and its sequence number
  std::vector<unsigned char> frame;
  unsigned long long frameCount;
  Clock::time_point lastFrame;      // or the time of opening, before the first frame
  std::vector<VideoFrameSink *> sinks;
};

void ReadFrames(CaptureState& state, CameraSession& session)
{
  std::vector<unsigned char> work;
  std::string error;
  while (!state.stop)
  {
    if (!session.ReadFrame(work, error))
    {
      std::lock_guard<std::mutex> lock(state.mutex);
      state.lost = true;
      if (state.frameCount == 0)
        state.lostReason = "Video capture: the camera '" + state.name + "' could not be started: " + error + ".";
      else
        state.lostReason = "Video capture: the camera '" + state.name + "' stopped delivering frames (" + error + "); the last frame is kept.";
      state.cond.notify_all();
      return;
    }
    if (work.size() != size_t(state.width) * state.height * 3)
      continue;
    std::lock_guard<std::mutex> lock(state.mutex);
    state.frame.swap(work);
    state.frameCount++;
    state.lastFrame = Clock::now();
    for (size_t i = 0; i < state.sinks.size(); i++)
      state.sinks[i]->FrameArrived(&state.frame[0], state.width, state.height);
    state.cond.notify_all();
  }
}

// the body of a reader thread: open, read until told to stop, release
void ReaderThread(std::shared_ptr<CaptureState> state, std::string name, unsigned int width, unsigned int height)
{
  std::string error;
  if (CameraThreadBegin(error))
  {
    CameraSession *session = NULL;
    try
    {
      session = OpenCamera(name, width, height, error);
    }
    catch (std::exception& e)
    {
      error = std::string("Video capture: ") + e.what();
    }
    {
      std::lock_guard<std::mutex> lock(state->mutex);
      if (session != NULL)
      {
        state->name = session->Name();
        state->width = session->Width();
        state->height = session->Height();
        state->frame.assign(size_t(state->width) * state->height * 3, 0);
        state->lastFrame = Clock::now();
      }
      else
        state->openError = error.empty() ? std::string("Video capture: the camera could not be opened.") : error;
      state->phase = session != NULL ? CaptureState::kRunning : CaptureState::kEnded;
      state->cond.notify_all();
    }
    if (session != NULL)
    {
      try
      {
        ReadFrames(*state, *session);
      }
      catch (std::exception& e)
      {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->lost = true;
        state->lostReason = std::string("Video capture: ") + e.what();
      }
      delete session; // releases the camera
    }
    CameraThreadEnd();
  }
  else
  {
    std::lock_guard<std::mutex> lock(state->mutex);
    state->openError = error;
    state->phase = CaptureState::kEnded;
    state->cond.notify_all();
  }
  ReaderFinished();
  std::lock_guard<std::mutex> lock(state->mutex);
  state->phase = CaptureState::kEnded;
  state->threadDone = true;
  state->cond.notify_all();
}

class Device : public VideoDevice
{
public:
  Device() : m_State(std::make_shared<CaptureState>()), m_Finished(true) {}
  ~Device() { Close(); }

  void Start(const std::string& name, unsigned int width, unsigned int height);

  const std::string& GetName() const { return m_State->name; }
  unsigned int GetWidth() const { return m_State->width; }
  unsigned int GetHeight() const { return m_State->height; }
  unsigned long long GetFrameCount() const;
  bool WaitFrames(unsigned long long count, unsigned int timeoutMs);
  bool CopyLatestFrame(unsigned long long& seq, VideoFrameSink& sink);
  void AddSink(VideoFrameSink *sink);
  void RemoveSink(VideoFrameSink *sink);
  bool IsLost(std::string *reason) const;
  double GetSecondsSinceLastFrame() const;
  bool Close();

private:
  std::shared_ptr<CaptureState> m_State;
  std::thread m_Thread;
  bool m_Finished;
};

void Device::Start(const std::string& name, unsigned int width, unsigned int height)
{
  ReaderStarting();
  try
  {
    m_Thread = std::thread(ReaderThread, m_State, name, width, height);
  }
  catch (...)
  {
    ReaderFinished();
    throw;
  }
  std::unique_lock<std::mutex> lock(m_State->mutex);
  if (!m_State->cond.wait_for(lock, Ms(kOpenTimeoutMs), [this] { return m_State->phase != CaptureState::kOpening; }))
  {
    // the backend hangs in opening the camera: leave the thread to finish on its own; it
    // stays a live reader until then, which keeps the next open waiting
    m_State->stop = true;
    lock.unlock();
    m_Thread.detach();
    throw std::runtime_error("Video capture: the camera did not respond within " + std::to_string(kOpenTimeoutMs / 1000) + " seconds.");
  }
  if (!m_State->openError.empty())
  {
    std::string error(m_State->openError);
    lock.unlock();
    m_Thread.join();
    throw std::runtime_error(error);
  }
}

unsigned long long Device::GetFrameCount() const
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  return m_State->frameCount;
}

bool Device::WaitFrames(unsigned long long count, unsigned int timeoutMs)
{
  std::unique_lock<std::mutex> lock(m_State->mutex);
  m_State->cond.wait_for(lock, Ms(timeoutMs), [this, count]
                         { return m_State->frameCount >= count || m_State->lost || m_State->phase == CaptureState::kEnded; });
  return m_State->frameCount >= count;
}

bool Device::CopyLatestFrame(unsigned long long& seq, VideoFrameSink& sink)
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  if (m_State->frameCount == 0 || m_State->frameCount == seq)
    return false;
  sink.FrameArrived(&m_State->frame[0], m_State->width, m_State->height);
  seq = m_State->frameCount;
  return true;
}

void Device::AddSink(VideoFrameSink *sink)
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  m_State->sinks.push_back(sink);
}

void Device::RemoveSink(VideoFrameSink *sink)
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  m_State->sinks.erase(std::remove(m_State->sinks.begin(), m_State->sinks.end(), sink), m_State->sinks.end());
}

bool Device::IsLost(std::string *reason) const
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  if (m_State->lost && reason != NULL)
    *reason = m_State->lostReason;
  return m_State->lost;
}

double Device::GetSecondsSinceLastFrame() const
{
  std::lock_guard<std::mutex> lock(m_State->mutex);
  return std::chrono::duration<double>(Clock::now() - m_State->lastFrame).count();
}

bool Device::Close()
{
  if (!m_Thread.joinable())
    return m_Finished;
  std::unique_lock<std::mutex> lock(m_State->mutex);
  m_State->sinks.clear();
  m_State->stop = true;
  m_Finished = m_State->cond.wait_for(lock, Ms(kCloseTimeoutMs), [this] { return m_State->threadDone; });
  lock.unlock();
  if (m_Finished)
    m_Thread.join();
  else
    m_Thread.detach(); // the thread holds its own reference to the state
  return m_Finished;
}

struct ListState
{
  ListState() : done(false), ok(false) {}
  std::mutex mutex;
  std::condition_variable cond;
  bool done;
  bool ok;
  std::vector<std::string> names;
};

} // end of anonymous namespace

void SetVideoNotifier(VideoNotifier notifier)
{
  Notifier = notifier;
}

void VideoNotify(const std::string& message)
{
  VideoNotifier notifier = Notifier;
  if (notifier != NULL)
    notifier(message);
}

bool VideoCaptureSupported(std::string *reason)
{
  return CameraBackendPresent(reason);
}

bool ListVideoDevices(std::vector<std::string>& names)
{
  names.clear();
  if (!VideoCaptureSupported(NULL))
    return true; // no backend: no devices, which is not a failure of the search

  // one search at a time: if an earlier one has not returned (a hanging driver), say at
  // once that the search failed, rather than wait again and leave another thread behind
  static std::mutex pendingMutex;
  static std::shared_ptr<ListState> pending;
  std::shared_ptr<ListState> state;
  {
    std::lock_guard<std::mutex> lock(pendingMutex);
    if (pending)
    {
      std::lock_guard<std::mutex> stateLock(pending->mutex);
      if (!pending->done)
        return false;
    }
    pending = state = std::make_shared<ListState>();
  }
  try
  {
    // the search runs on a thread of its own, which is left to finish alone if it
    // takes too long
    std::thread([state]
    {
      std::vector<std::string> found;
      std::string error;
      bool ok = false;
      if (CameraThreadBegin(error))
      {
        ok = EnumerateCameras(found);
        CameraThreadEnd();
      }
      std::lock_guard<std::mutex> lock(state->mutex);
      state->names.swap(found);
      state->ok = ok;
      state->done = true;
      state->cond.notify_all();
    }).detach();
  }
  catch (std::exception&)
  {
    std::lock_guard<std::mutex> lock(state->mutex);
    state->done = true;
    return false;
  }
  std::unique_lock<std::mutex> lock(state->mutex);
  if (!state->cond.wait_for(lock, Ms(kListTimeoutMs), [&state] { return state->done; }) || !state->ok)
    return false;
  names = state->names;
  return true;
}

std::shared_ptr<VideoDevice> OpenVideoDevice(const std::string& name, unsigned int width, unsigned int height,
                                             const std::atomic<bool> *cancel)
{
  std::string reason;
  if (!VideoCaptureSupported(&reason))
    throw std::runtime_error(reason);

  const std::string cancelled("Video capture: the render was stopped before the camera was opened.");
  auto stopped = [cancel] { return cancel != NULL && *cancel; };

  Clock::time_point until;
  {
    // the waits are done in short steps, so that a stop is noticed
    std::unique_lock<std::mutex> lock(ReaderMutex);
    Clock::time_point giveUp = Clock::now() + Ms(kReaderWaitMs);
    while (LiveReaders != 0 && !stopped())
    {
      if (Clock::now() >= giveUp)
        throw std::runtime_error("Video capture: the camera has not been released by the previous render yet; try again shortly.");
      ReaderCond.wait_for(lock, Ms(50));
    }
    until = Released ? LastRelease + Ms(kReopenPauseMs) : Clock::now();
  }
  if (until - Clock::now() > Ms(500))
    VideoNotify("Video capture: waiting for the camera to become available again.");
  while (Clock::now() < until && !stopped())
    std::this_thread::sleep_for(std::min<Clock::duration>(until - Clock::now(), Ms(50)));
  if (stopped())
    throw std::runtime_error(cancelled);

  std::shared_ptr<Device> device(std::make_shared<Device>());
  device->Start(name, width, height);
  return device;
}

bool WaitForVideoReaders(unsigned int timeoutMs)
{
  std::unique_lock<std::mutex> lock(ReaderMutex);
  return ReaderCond.wait_for(lock, Ms(timeoutMs), [] { return LiveReaders == 0; });
}

}
