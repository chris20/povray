//******************************************************************************
///
/// @file tests/windows/test_taskbar.cpp
///
/// Tests of the progress of a render on the taskbar's button
/// (windows/pvtaskbar). The taskbar of the computer is not used: a stand-in
/// writes down what it would be told.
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

#include <windows.h>
#include <shobjidl.h>

#include <string>

#include "pvtaskbar.h"

#include "check.h"

using namespace povwin ;

namespace
{

std::string             Told ;          // what the stand-ins were told, one word for each call
int                     Living ;        // how many of them there are
bool                    None ;          // Windows has none

class StandIn : public ITaskbarList3
{
public:
  StandIn () : m_References (1) { Living++ ; Told += "made " ; }
  virtual ~StandIn () { Living-- ; }

  STDMETHODIMP QueryInterface (REFIID, void **) { return (E_NOINTERFACE) ; }
  STDMETHODIMP_(ULONG) AddRef () { return (++m_References) ; }
  STDMETHODIMP_(ULONG) Release ()
  {
    const ULONG n = --m_References ;
    if (n == 0)
      delete this ;
    return (n) ;
  }

  STDMETHODIMP SetProgressState (HWND Window, TBPFLAG Flags)
  {
    CHECK (Window == (HWND) 77) ;
    Told += Flags == TBPF_NOPROGRESS ? "plain " : Flags == TBPF_INDETERMINATE ? "atwork " : Flags == TBPF_NORMAL ? "green " :
            Flags == TBPF_PAUSED ? "yellow " : Flags == TBPF_ERROR ? "red " : "? " ;
    return (S_OK) ;
  }
  STDMETHODIMP SetProgressValue (HWND Window, ULONGLONG Done, ULONGLONG Total)
  {
    CHECK (Window == (HWND) 77) ;
    Told += std::to_string (Done) + "/" + std::to_string (Total) + " " ;
    return (S_OK) ;
  }

  STDMETHODIMP HrInit () { return (S_OK) ; }
  STDMETHODIMP AddTab (HWND) { return (Wrong ()) ; }
  STDMETHODIMP DeleteTab (HWND) { return (Wrong ()) ; }
  STDMETHODIMP ActivateTab (HWND) { return (Wrong ()) ; }
  STDMETHODIMP SetActiveAlt (HWND) { return (Wrong ()) ; }
  STDMETHODIMP MarkFullscreenWindow (HWND, BOOL) { return (Wrong ()) ; }
  STDMETHODIMP RegisterTab (HWND, HWND) { return (Wrong ()) ; }
  STDMETHODIMP UnregisterTab (HWND) { return (Wrong ()) ; }
  STDMETHODIMP SetTabOrder (HWND, HWND) { return (Wrong ()) ; }
  STDMETHODIMP SetTabActive (HWND, HWND, DWORD) { return (Wrong ()) ; }
  STDMETHODIMP ThumbBarAddButtons (HWND, UINT, LPTHUMBBUTTON) { return (Wrong ()) ; }
  STDMETHODIMP ThumbBarUpdateButtons (HWND, UINT, LPTHUMBBUTTON) { return (Wrong ()) ; }
  STDMETHODIMP ThumbBarSetImageList (HWND, HIMAGELIST) { return (Wrong ()) ; }
  STDMETHODIMP SetOverlayIcon (HWND, HICON, LPCWSTR) { return (Wrong ()) ; }
  STDMETHODIMP SetThumbnailTooltip (HWND, LPCWSTR) { return (Wrong ()) ; }
  STDMETHODIMP SetThumbnailClip (HWND, RECT *) { return (Wrong ()) ; }

private:
  static HRESULT Wrong (void)
  {
    Told += "wrong " ;
    return (E_NOTIMPL) ;
  }

  ULONG       m_References ;
} ;

ITaskbarList3 *MakeStandIn (void)
{
  return (None ? NULL : new StandIn) ;
}

// what was told since the last time
std::string Since (void)
{
  std::string s ;

  s.swap (Told) ;
  if (!s.empty ())
    s.erase (s.size () - 1) ;
  return (s) ;
}

ButtonProgress Progress (ButtonState State, unsigned long long Done = 0, unsigned long long Total = 0)
{
  const ButtonProgress p = { State, Done, Total } ;

  return (p) ;
}

} // namespace

TEST_GROUP (TaskbarProgress)
{
  static const struct
  {
    const char      *What ;
    RenderProgress  Render ;            // Rendering, Paused, RealTime, Percent, Frame, Frames, Failed
    ButtonProgress  Button ;
  } cases [] =
  {
    { "nothing runs",             { false, false, false, 100,  0,  0, false }, { bsPlain, 0, 0 } },
    { "it failed",                { false, false, false,  37,  0,  0, true  }, { bsFailed, 1, 1 } },
    { "it parses",                { true,  false, false,   0,  0,  0, false }, { bsAtWork, 0, 0 } },
    { "it renders",               { true,  false, false,  37,  0,  0, false }, { bsProgress, 37, 100 } },
    { "it is written",            { true,  false, false, 100,  0,  0, false }, { bsProgress, 100, 100 } },
    { "the one before failed",    { true,  false, false,  37,  0,  0, true  }, { bsProgress, 37, 100 } },
    { "paused",                   { true,  true,  false,  37,  0,  0, false }, { bsPaused, 37, 100 } },
    { "paused, seen all the same", { true, true,  false,   0,  0,  0, false }, { bsPaused, 10, 100 } },
    { "paused, nearly nothing",   { true,  true,  false,   3,  0,  0, false }, { bsPaused, 10, 100 } },
    { "in real time",             { true,  false, true,   37,  0,  0, false }, { bsPlain, 0, 0 } },
    { "in real time, paused",     { true,  true,  true,    0,  0,  0, false }, { bsPlain, 0, 0 } },
    { "before the first picture", { true,  false, false,   0,  0, 10, false }, { bsAtWork, 0, 0 } },
    { "the first is parsed",      { true,  false, false,   0,  1, 10, false }, { bsAtWork, 0, 0 } },
    { "half of the first",        { true,  false, false,  50,  1, 10, false }, { bsProgress, 50, 1000 } },
    { "the fourth is parsed",     { true,  false, false,   0,  4, 10, false }, { bsProgress, 300, 1000 } },
    { "the last one is done",     { true,  false, false, 100, 10, 10, false }, { bsProgress, 1000, 1000 } },
    { "an animation, paused",     { true,  true,  false,   0,  2, 40, false }, { bsPaused, 400, 4000 } },
    { "one picture of one",       { true,  false, false,  12,  1,  1, false }, { bsProgress, 12, 100 } },
    { "very many pictures",       { true,  false, false,  50, 2000000000, 2000000000, false }, { bsProgress, 199999999950ull, 200000000000ull } },
    { "numbers that cannot be",   { true,  false, false, 120, 11, 10, false }, { bsProgress, 1000, 1000 } },
    { "less than nothing",        { true,  false, false,  -5,  0,  0, false }, { bsAtWork, 0, 0 } },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    const ButtonProgress p = ProgressOnButton (cases [i].Render) ;

    CHECK_CONTEXT ("%s", cases [i].What) ;
    CHECK_EQ ((int) p.State, (int) cases [i].Button.State) ;
    CHECK_EQ (p.Done, cases [i].Button.Done) ;
    CHECK_EQ (p.Total, cases [i].Button.Total) ;
  }
}

TEST_GROUP (TaskbarPictureByPicture)
{
  // the number of the picture and the percentage, as they are read one after the other, and what counts
  static const struct
  {
    int         Frame ;
    int         Percent ;
    int         Counts ;
  } steps [] =
  {
    { 0,   0,   0 },                    // a single picture
    { 0,  40,  40 },
    { 0, 100, 100 },
    { 0,   0,   0 },                    // another one
    { 0,   3,   3 },
    { 0, 100, 100 },
    { 0,   0,   0 },                    // an animation
    { 1,   0,   0 },
    { 1,  60,  60 },
    { 1, 100, 100 },
    { 2, 100,   0 },                    // the second is parsed
    { 2, 100,   0 },
    { 2,   1,   1 },
    { 2, 100, 100 },
    { 3, 100,   0 },                    // the third is done before it is looked at again
    { 4, 100,   0 },
    { 4,  50,  50 },
    { 5,   0,   0 },                    // (the front end has taken it back itself)
    { 5,  10,  10 },
    { 0,   0,   0 },                    // stopped there, and a single picture
    { 0,  10,  10 },
  } ;
  PicturePercent percent ;

  for (size_t i = 0 ; i < sizeof (steps) / sizeof (steps [0]) ; i++)
  {
    CHECK_CONTEXT ("step %d: picture %d, %d%%", (int) i, steps [i].Frame, steps [i].Percent) ;
    CHECK_EQ (percent.Of (steps [i].Frame, steps [i].Percent), steps [i].Counts) ;
  }
}

TEST_GROUP (TaskbarButtonIsTold)
{
  const HWND    window = (HWND) 77 ;

  Told.clear () ;
  None = false ;
  {
    TaskbarButton button (&MakeStandIn) ;

    CHECK_CONTEXT ("before there is a button") ;
    button.Show (Progress (bsProgress, 1, 100)) ;
    button.Show (Progress (bsProgress, 2, 100)) ;
    CHECK_EQ (Since (), std::string ("")) ;
    button.Created (window) ;
    CHECK_EQ (Since (), std::string ("made green 2/100")) ;

    CHECK_CONTEXT ("only what has changed") ;
    button.Show (Progress (bsProgress, 2, 100)) ;
    CHECK_EQ (Since (), std::string ("")) ;
    button.Show (Progress (bsProgress, 3, 100)) ;
    CHECK_EQ (Since (), std::string ("3/100")) ;
    button.Show (Progress (bsPaused, 10, 100)) ;
    CHECK_EQ (Since (), std::string ("yellow 10/100")) ;
    button.Show (Progress (bsProgress, 3, 100)) ;
    CHECK_EQ (Since (), std::string ("green 3/100")) ;
    button.Show (Progress (bsAtWork)) ;
    button.Show (Progress (bsAtWork)) ;
    CHECK_EQ (Since (), std::string ("atwork")) ;
    button.Show (Progress (bsProgress, 1, 200)) ;
    CHECK_EQ (Since (), std::string ("green 1/200")) ;
    button.Show (Progress (bsFailed, 1, 1)) ;
    CHECK_EQ (Since (), std::string ("red 1/1")) ;
    button.Show (Progress (bsPlain)) ;
    button.Show (Progress (bsPlain)) ;
    CHECK_EQ (Since (), std::string ("plain")) ;

    CHECK_CONTEXT ("another button, for the same window") ;
    button.Show (Progress (bsPaused, 50, 100)) ;
    Since () ;
    button.Created (window) ;
    CHECK_EQ (Since (), std::string ("made yellow 50/100")) ;
    CHECK_EQ (Living, 1) ;

    CHECK_CONTEXT ("the window has gone") ;
    button.Gone () ;
    CHECK_EQ (Living, 0) ;
    button.Show (Progress (bsProgress, 60, 100)) ;
    button.Gone () ;
    CHECK_EQ (Since (), std::string ("")) ;
  }
  {
    CHECK_CONTEXT ("a button with nothing to show") ;
    TaskbarButton button (&MakeStandIn) ;
    button.Created (window) ;
    CHECK_EQ (Since (), std::string ("made")) ;
    button.Show (Progress (bsPlain)) ;
    CHECK_EQ (Since (), std::string ("")) ;
  }
  CHECK_EQ (Living, 0) ;                            // the destructor lets it go
  {
    CHECK_CONTEXT ("Windows has none") ;
    None = true ;
    TaskbarButton button (&MakeStandIn) ;
    button.Created (window) ;
    button.Show (Progress (bsProgress, 1, 100)) ;
    button.Created (window) ;
    CHECK_EQ (Since (), std::string ("")) ;
    None = false ;
  }
}
