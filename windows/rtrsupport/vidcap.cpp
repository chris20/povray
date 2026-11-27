//******************************************************************************
///
/// @file windows/rtrsupport/vidcap.cpp
///
/// The camera backend of video capture for the RTR subsystem: cameras are
/// listed, opened and read through the Windows Media Foundation source reader.
/// It is called only from the threads of the device layer (vidcapdev.cpp).
///
/// @author Christopher J. Cason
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

// the Media Foundation source reader is only declared when the target is Windows 7 or
// later, while the project as a whole targets an older version. this file alone raises
// the target; besides the system headers it includes only rtrvidcap.h (standard library
// only) and syspovdebug.h, so no structure shared with the rest of POV-Ray can change
// its layout here.
//
// the Media Foundation DLLs are delay-loaded (see the pvengine project), so that POV-Ray
// still starts on systems that lack them (the 'N' editions of Windows without the media
// feature pack). nothing here calls into them before CameraBackendPresent() has found
// and loaded all three.
#undef WINVER
#undef _WIN32_WINNT
#define WINVER       0x0601
#define _WIN32_WINNT 0x0601

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "rtrvidcap.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

namespace
{

// the size used when a scene does not ask for one, if the device offers it
const unsigned int kDefaultWidth = 640;
const unsigned int kDefaultHeight = 480;

const char *const kPrivacyHint = "Video capture: Windows refused access to the camera. Check Settings > Privacy & security > "
                                 "Camera: 'Camera access' and 'Let desktop apps access your camera' must both be on.";

template <class T> void SafeRelease(T*& p)
{
  if (p != NULL)
  {
    p->Release();
    p = NULL;
  }
}

std::string HResultText(HRESULT hr)
{
  char buf[32];
  sprintf_s(buf, "0x%08lX", (unsigned long) hr);
  return buf;
}

// the GUI is ANSI, so device names are handed out in the ANSI code page
std::string Narrow(const wchar_t *s)
{
  if (s == NULL || *s == 0)
    return std::string();
  int n = WideCharToMultiByte(CP_ACP, 0, s, -1, NULL, 0, NULL, NULL);
  if (n <= 1)
    return std::string();
  std::string result(n - 1, '\0');
  WideCharToMultiByte(CP_ACP, 0, s, -1, &result[0], n, NULL, NULL);
  return result;
}

std::string SizeText(unsigned int width, unsigned int height)
{
  return std::to_string(width) + "x" + std::to_string(height);
}

// errors that mean the camera is used by something else, or went away; anything else is
// reported with its code
std::string DescribeDeviceError(HRESULT hr)
{
  switch (hr)
  {
    case MF_E_HW_MFT_FAILED_START_STREAMING:
    case MF_E_VIDEO_RECORDING_DEVICE_PREEMPTED:
    case HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION):
    case HRESULT_FROM_WIN32(ERROR_BUSY):
      return "the camera is probably in use by another program (error " + HResultText(hr) + ")";

    case MF_E_VIDEO_RECORDING_DEVICE_INVALIDATED:
    case HRESULT_FROM_WIN32(ERROR_DEVICE_NOT_CONNECTED):
    case HRESULT_FROM_WIN32(ERROR_DEVICE_REMOVED):
    case HRESULT_FROM_WIN32(ERROR_GEN_FAILURE):
      return "the camera was disconnected or disabled (error " + HResultText(hr) + ")";

    case E_ACCESSDENIED:
      return "Windows withdrew access to the camera (error " + HResultText(hr) + ")";

    default:
      return "error " + HResultText(hr);
  }
}

// a frame size offered natively, and the first native type of that size
struct VideoSizeType
{
  UINT32 width;
  UINT32 height;
  DWORD index;
};

// whether this thread started COM and Media Foundation in CameraThreadBegin()
thread_local bool ThreadCom = false;
thread_local bool ThreadMF = false;

// the capture devices present
class DeviceList
{
public:
  DeviceList() : m_Devices(NULL), m_Count(0) {}
  ~DeviceList()
  {
    for (UINT32 i = 0; i < m_Count; i++)
      SafeRelease(m_Devices[i]);
    if (m_Devices != NULL)
      CoTaskMemFree(m_Devices);
  }

  HRESULT Enumerate(void);
  UINT32 Count(void) const { return m_Count; }
  IMFActivate *Get(UINT32 i) const { return m_Devices[i]; }
  const std::vector<std::string>& Names(void) const { return m_Names; }

private:
  IMFActivate **m_Devices;
  UINT32 m_Count;
  std::vector<std::string> m_Names;
};

HRESULT DeviceList::Enumerate(void)
{
  IMFAttributes *attr = NULL;
  HRESULT hr = MFCreateAttributes(&attr, 1);
  if (SUCCEEDED(hr))
    hr = attr->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID);
  if (SUCCEEDED(hr))
    hr = MFEnumDeviceSources(attr, &m_Devices, &m_Count);
  SafeRelease(attr);
  if (FAILED(hr))
  {
    m_Devices = NULL;
    m_Count = 0;
    return hr;
  }
  for (UINT32 i = 0; i < m_Count; i++)
  {
    WCHAR *wname = NULL;
    UINT32 len = 0;
    std::string name;
    if (SUCCEEDED(m_Devices[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &wname, &len)))
    {
      name = Narrow(wname);
      CoTaskMemFree(wname);
    }
    m_Names.push_back(name.empty() ? std::string("Video capture device") : name);
  }
  return S_OK;
}

// one opened camera
class MFSession : public CameraSession
{
public:
  MFSession() : m_Device(NULL), m_Source(NULL), m_Reader(NULL), m_Width(0), m_Height(0), m_Stride(0) {}
  ~MFSession();

  std::string Open(const std::string& requestedName, unsigned int width, unsigned int height);

  const std::string& Name() const { return m_Name; }
  unsigned int Width() const { return m_Width; }
  unsigned int Height() const { return m_Height; }
  bool ReadFrame(std::vector<unsigned char>& rgb, std::string& error);

private:
  DeviceList m_Devices;
  IMFActivate *m_Device;
  IMFMediaSource *m_Source;
  IMFSourceReader *m_Reader;
  std::string m_Name;
  unsigned int m_Width;
  unsigned int m_Height;
  LONG m_Stride;

  bool ReadOutputType(void);
  bool Convert(IMFSample *sample, std::vector<unsigned char>& rgb);
};

MFSession::~MFSession()
{
  // releasing the reader also shuts the media source down; the explicit shutdown
  // afterwards then just reports MF_E_SHUTDOWN, which is expected.
  SafeRelease(m_Reader);
  if (m_Source != NULL)
  {
    m_Source->Shutdown();
    SafeRelease(m_Source);
  }
  if (m_Device != NULL)
    m_Device->ShutdownObject(); // owned by m_Devices
}

std::string MFSession::Open(const std::string& requestedName, unsigned int width, unsigned int height)
{
  const std::string prefix("Video capture: ");
  HRESULT hr;

  if (FAILED(hr = m_Devices.Enumerate()))
    return prefix + "the list of capture devices could not be read (error " + HResultText(hr) + ").";
  if (m_Devices.Count() == 0)
    return prefix + "no video capture device (camera) was found.";

  // the first device of that name; the first of all if the name is empty or not present
  const std::vector<std::string>& names = m_Devices.Names();
  std::vector<std::string>::const_iterator it = std::find(names.begin(), names.end(), requestedName);
  UINT32 index = it != names.end() ? UINT32(it - names.begin()) : 0;
  m_Name = names[index];
  const std::string device("the camera '" + m_Name + "'");

  if (FAILED(hr = m_Devices.Get(index)->ActivateObject(IID_PPV_ARGS(&m_Source))))
    return hr == E_ACCESSDENIED ? kPrivacyHint : prefix + device + " could not be opened: " + DescribeDeviceError(hr) + ".";
  m_Device = m_Devices.Get(index);

  IMFAttributes *attr = NULL;
  hr = MFCreateAttributes(&attr, 1);
  if (SUCCEEDED(hr))
    hr = attr->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
  if (SUCCEEDED(hr))
    hr = MFCreateSourceReaderFromMediaSource(m_Source, attr, &m_Reader);
  SafeRelease(attr);
  if (SUCCEEDED(hr))
    hr = m_Reader->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE);
  if (SUCCEEDED(hr))
    hr = m_Reader->SetStreamSelection(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), TRUE);
  if (FAILED(hr))
    return prefix + device + " could not be opened for reading: " + DescribeDeviceError(hr) + ".";

  // the native types: the first type of each size is the one used (there is no scaling)
  std::vector<VideoSizeType> types;
  for (DWORD i = 0; ; i++)
  {
    IMFMediaType *mt = NULL;
    hr = m_Reader->GetNativeMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), i, &mt);
    if (hr == MF_E_NO_MORE_TYPES)
      break;
    if (FAILED(hr))
      return prefix + "the formats of " + device + " could not be read: " + DescribeDeviceError(hr) + ".";
    VideoSizeType t = { 0, 0, i };
    MFGetAttributeSize(mt, MF_MT_FRAME_SIZE, &t.width, &t.height);
    SafeRelease(mt);
    bool known = false;
    for (size_t j = 0; j < types.size() && !known; j++)
      known = types[j].width == t.width && types[j].height == t.height;
    if (!known && t.width > 0 && t.height > 0)
      types.push_back(t);
  }
  if (types.empty())
    return prefix + device + " offers no video format.";
  std::sort(types.begin(), types.end(), [](const VideoSizeType& a, const VideoSizeType& b)
            { return size_t(a.width) * a.height > size_t(b.width) * b.height; });

  // the size asked for, or 640x480 if offered, else the smallest
  const VideoSizeType *chosen = NULL;
  unsigned int wantW = width != 0 ? width : kDefaultWidth;
  unsigned int wantH = width != 0 ? height : kDefaultHeight;
  for (size_t i = 0; i < types.size(); i++)
    if (types[i].width == wantW && types[i].height == wantH)
      chosen = &types[i];
  if (chosen == NULL)
  {
    if (width != 0)
    {
      std::string list;
      for (size_t i = 0; i < types.size(); i++)
        list += (i == 0 ? "" : ", ") + SizeText(types[i].width, types[i].height);
      return prefix + device + " does not offer " + SizeText(width, height) + "; the sizes it offers are " + list + ".";
    }
    chosen = &types.back();
  }
  width = chosen->width;
  height = chosen->height;

  IMFMediaType *native = NULL;
  hr = m_Reader->GetNativeMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), chosen->index, &native);
  if (SUCCEEDED(hr))
    hr = m_Reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), NULL, native);
  SafeRelease(native);
  if (FAILED(hr))
    return prefix + device + " could not be set to " + SizeText(width, height) + ": " + DescribeDeviceError(hr) + ".";

  // ask the source reader's video processor for RGB32 (B,G,R,X bytes) at the same size
  IMFMediaType *output = NULL;
  hr = MFCreateMediaType(&output);
  if (SUCCEEDED(hr))
    hr = output->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
  if (SUCCEEDED(hr))
    hr = output->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
  if (SUCCEEDED(hr))
    hr = MFSetAttributeSize(output, MF_MT_FRAME_SIZE, width, height);
  if (SUCCEEDED(hr))
    hr = m_Reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), NULL, output);
  SafeRelease(output);
  if (FAILED(hr) || !ReadOutputType() || m_Width != width || m_Height != height)
    return prefix + "the frames of " + device + " could not be converted to RGB at " + SizeText(width, height) + ".";
  return std::string();
}

// read the size and the stride of the current output type
bool MFSession::ReadOutputType(void)
{
  IMFMediaType *mt = NULL;
  if (FAILED(m_Reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &mt)))
    return false;
  GUID subtype = GUID_NULL;
  UINT32 width = 0, height = 0, stride = 0;
  bool ok = SUCCEEDED(mt->GetGUID(MF_MT_SUBTYPE, &subtype)) && subtype == MFVideoFormat_RGB32 &&
            SUCCEEDED(MFGetAttributeSize(mt, MF_MT_FRAME_SIZE, &width, &height)) && width > 0 && height > 0;
  if (ok)
  {
    // the default stride is negative for an image stored bottom-up
    if (SUCCEEDED(mt->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)))
      m_Stride = LONG(INT32(stride));
    else
      ok = SUCCEEDED(MFGetStrideForBitmapInfoHeader(subtype.Data1, width, &m_Stride));
  }
  SafeRelease(mt);
  if (ok)
  {
    m_Width = width;
    m_Height = height;
  }
  return ok;
}

// convert one RGB32 sample to packed R,G,B, top row first
bool MFSession::Convert(IMFSample *sample, std::vector<unsigned char>& rgb)
{
  IMFMediaBuffer *buffer = NULL;
  if (FAILED(sample->ConvertToContiguousBuffer(&buffer)))
    return false;

  IMF2DBuffer *buffer2D = NULL;
  BYTE *scan0 = NULL;
  LONG pitch = 0;
  bool locked2D = false;
  bool locked = false;

  // a 2D buffer reports its own pitch (negative if bottom-up); otherwise the default
  // stride of the media type applies
  if (SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&buffer2D))))
  {
    locked2D = SUCCEEDED(buffer2D->Lock2D(&scan0, &pitch));
    if (!locked2D)
      SafeRelease(buffer2D);
  }
  if (!locked2D)
  {
    BYTE *data = NULL;
    DWORD maxLength = 0, length = 0;
    if (SUCCEEDED(buffer->Lock(&data, &maxLength, &length)))
    {
      locked = true;
      size_t rowBytes = size_t(std::abs(m_Stride));
      if (length >= rowBytes * m_Height)
      {
        pitch = m_Stride;
        scan0 = m_Stride < 0 ? data + rowBytes * (m_Height - 1) : data;
      }
    }
  }

  bool ok = scan0 != NULL && size_t(std::abs(pitch)) >= size_t(m_Width) * 4;
  if (ok)
  {
    rgb.resize(size_t(m_Width) * m_Height * 3);
    unsigned char *dst = &rgb[0];
    for (unsigned int y = 0; y < m_Height; y++)
    {
      const BYTE *src = scan0 + LONG_PTR(y) * pitch;
      for (unsigned int x = 0; x < m_Width; x++, src += 4, dst += 3)
      {
        dst[0] = src[2];
        dst[1] = src[1];
        dst[2] = src[0];
      }
    }
  }

  if (locked2D)
    buffer2D->Unlock2D();
  else if (locked)
    buffer->Unlock();
  SafeRelease(buffer2D);
  SafeRelease(buffer);
  return ok;
}

bool MFSession::ReadFrame(std::vector<unsigned char>& rgb, std::string& error)
{
  for (;;)
  {
    DWORD stream = 0, flags = 0;
    LONGLONG timestamp = 0;
    IMFSample *sample = NULL;
    HRESULT hr = m_Reader->ReadSample(DWORD(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, &stream, &flags, &timestamp, &sample);
    if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR) != 0)
      error = DescribeDeviceError(FAILED(hr) ? hr : E_FAIL);
    else if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
      error = "the device ended the stream";
    else if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0)
      error = "the device changed its format";
    if (!error.empty())
    {
      SafeRelease(sample);
      return false;
    }
    if (sample == NULL)
      continue; // a stream tick or similar
    bool converted = Convert(sample, rgb);
    SafeRelease(sample);
    if (converted)
      return true;
  }
}

bool LoadMediaFoundation(void)
{
  static const wchar_t *const dlls[] = { L"mfplat.dll", L"mf.dll", L"mfreadwrite.dll" };
  wchar_t dir[MAX_PATH];
  UINT n = GetSystemDirectoryW(dir, MAX_PATH);
  if (n == 0 || n >= MAX_PATH)
    return false;
  // the modules stay loaded: the delay-load helper finds them when they are first called
  for (size_t i = 0; i < sizeof(dlls) / sizeof(dlls[0]); i++)
    if (LoadLibraryW((std::wstring(dir) + L"\\" + dlls[i]).c_str()) == NULL)
      return false;
  return true;
}

} // end of anonymous namespace

bool CameraBackendPresent(std::string *reason)
{
  static const bool present = LoadMediaFoundation();
  if (!present && reason != NULL)
    *reason = "Video capture: this system lacks Windows Media Foundation, which video capture needs "
              "(the 'N' editions of Windows get it with the Media Feature Pack).";
  return present;
}

bool CameraThreadBegin(std::string& error)
{
  HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
  ThreadCom = SUCCEEDED(hr);
  if (ThreadCom)
  {
    hr = MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);
    ThreadMF = SUCCEEDED(hr);
  }
  if (!ThreadMF)
  {
    CameraThreadEnd();
    error = "Video capture: Media Foundation could not be started (error " + HResultText(hr) + ").";
    return false;
  }
  return true;
}

void CameraThreadEnd(void)
{
  if (ThreadMF)
    MFShutdown();
  if (ThreadCom)
    CoUninitialize();
  ThreadMF = ThreadCom = false;
}

bool EnumerateCameras(std::vector<std::string>& names)
{
  DeviceList devices;
  if (FAILED(devices.Enumerate()))
    return false;
  names = devices.Names();
  return true;
}

CameraSession *OpenCamera(const std::string& name, unsigned int width, unsigned int height, std::string& error)
{
  MFSession *session = new MFSession();
  error = session->Open(name, width, height);
  if (error.empty())
    return session;
  delete session;
  return NULL;
}

}
