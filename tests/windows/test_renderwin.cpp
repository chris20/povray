//******************************************************************************
///
/// @file tests/windows/test_renderwin.cpp
///
/// Tests of windows/pvrenderwin.h: whose window is in front, the last render's
/// or that of a picture file, and which of the two is on the screen, whatever
/// the order in which renders, picture files, the user and the main window come
/// and go.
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

#include "pvrenderwin.h"

#include <memory>
#include <string>
#include <vector>

#include "check.h"

using namespace povwin ;

namespace
{

// a display here is only a number: the renders have 1, 2, 3 and so on, the picture files 101, 102, ...
typedef RenderWindows<int> Windows ;

// What happens, as the program reports it. Only renders, the user, the settings and the main window at first; the last two are
// a picture file's.
enum Event
{
  evStart,                                          // a render starts
  evStartRealTime,                                  // a real-time render starts
  evAsk,                                            // it asks for its window
  evAskBehind,                                      // ... which is to stay hidden while its picture is behind the text, and it is there
  evAskElsewhere,                                   // ... which is to stay hidden then, but it is not there: an INI file is in front, for example
  evGone,                                           // the render window is destroyed
  evKeep,                                           // it is chosen that the window stays hidden while its picture is behind the text
  evUnkeep,                                         // ... and taken back, or the picture is behind the text no more
  evKeepAgain,                                      // the picture is behind the text again, and the window is to stay hidden for that
  evAway,                                           // the main window is minimized
  evBack,                                           // ... and restored
  evShow,                                           // Show Render Window
  evClose,                                          // the X of the window in front
  evOpen,                                           // a picture file is opened
  evCount
} ;

const char * const EventNames [] = { "start", "start real-time", "ask", "ask behind", "ask elsewhere", "gone", "keep", "unkeep", "keep again", "away", "back", "show", "close", "open" } ;

void Do (Windows& w, int event)
{
  switch (event)
  {
    case evStart :
    case evStartRealTime :
         // (the program closes a picture file first)
         w.ClosePicture () ;
         w.RenderStarts (false, event == evStartRealTime) ;
         break ;

    case evAsk :        w.RenderAsks (false, true) ;                break ;
    case evAskBehind :  w.RenderAsks (true, true) ;                 break ;
    case evAskElsewhere : w.RenderAsks (true, false) ;              break ;
    case evGone :       w.RenderWindowGone () ;                     break ;
    case evKeep :       w.Keep (true, true) ;                       break ;
    case evUnkeep :     w.Keep (false, true) ;                      break ;
    case evKeepAgain :  w.Keep (true, false) ;                      break ;
    case evAway :       w.MainWindowAway (true) ;                   break ;
    case evBack :       w.MainWindowAway (false) ;                  break ;
    case evShow :       w.Show () ;                                 break ;
    case evOpen :       w.OpenPicture (std::make_shared<int> (101)) ;  break ;

    case evClose :
         if (w.Picture () != NULL)
           w.ClosePicture () ;
         else
           w.Close () ;
         break ;
  }
}

std::string Text (const std::vector<int>& events)
{
  std::string s ;
  for (int e : events)
    s += std::string (s.empty () ? "" : ", ") + EventNames [e] ;
  return (s) ;
}

// all that can be asked of the render window, as text
std::string Answers (const Windows& w)
{
  return (std::string (w.RenderOnScreen () ? "on the screen" : "not on the screen") + (w.RenderShown () ? ", shown" : "") +
          (w.RenderKept () ? ", kept" : "") + (w.Away () ? ", away" : "")) ;
}

bool OnScreen (const std::vector<int>& events)
{
  Windows w ;
  for (int e : events)
    Do (w, e) ;
  return (w.RenderOnScreen ()) ;
}

// the next one of all sequences of so many events; false after the last
bool Next (std::vector<int> *events, int kinds)
{
  for (int& e : *events)
  {
    if (++e < kinds)
      return (true) ;
    e = 0 ;
  }
  return (false) ;
}

}

// renders, picture files and what the user does with them, in every order: whose window is in front, and whose picture is the
// last render's (which is what the picture behind the text shows)
TEST_GROUP (RenderWindowsWhose)
{
  enum { doRender, doStart, doOpen, doClose, doFail, doCount } ;
  int         wrong = 0 ;
  int         kept = 0 ;
  std::string first ;

  for (int length = 1 ; length <= 7 ; length++)
  {
    std::vector<int> steps (length, 0) ;
    do
    {
      Windows                     w ;
      std::shared_ptr<int>        render ;          // as the program holds it
      std::vector<std::weak_ptr<int> > pictures ;
      int                         renders = 0 ;
      int                         files = 100 ;
      int                         front = 0 ;       // what must be in front

      for (int step : steps)
      {
        switch (step)
        {
          case doRender :                           // a render that runs to its end
          case doStart :                            // ... that has only started, in the window of the one before
               w.ClosePicture () ;
               w.RenderStarts (false, false) ;
               if (step == doRender || renders == 0)
               {
                 render = std::make_shared<int> (++renders) ;
                 w.RenderAsks (false, true) ;
               }
               front = renders ;
               break ;

          case doOpen :                             // also while another one is open
               {
                 std::shared_ptr<int> picture = std::make_shared<int> (++files) ;
                 pictures.push_back (picture) ;
                 w.OpenPicture (picture) ;
                 front = files ;
               }
               break ;

          case doClose :
               if (w.Picture () != NULL)
                 w.ClosePicture () ;
               else
                 w.Close () ;
               front = renders ;
               break ;

          case doFail :                             // a file that cannot be shown: the program tells nobody
               break ;
        }
        const int *is = w.Front (render) ;
        bool ok = (is != NULL ? *is : 0) == front && (render != nullptr ? *render : 0) == renders && (w.Picture () != NULL) == (front > 100) ;
        // only the picture file that is in front is still in memory
        for (size_t i = 0 ; i < pictures.size () ; i++)
          kept += !pictures [i].expired () && (front <= 100 || i + 1 < pictures.size ()) ;
        if (!ok)
        {
          if (wrong++ == 0)
            for (int s : steps)
              first += " " + std::to_string (s) ;
          break ;
        }
      }
    }
    while (Next (&steps, doCount)) ;
  }
  CHECK_CONTEXT ("the first one that is wrong:%s", first.c_str ()) ;
  CHECK_EQ (wrong, 0) ;
  CHECK_EQ (kept, 0) ;
}

// While a picture file is open everything else goes on as if there were none: whatever has happened meanwhile, afterwards the
// render window is where it would have been. A render that starts closes the file.
TEST_GROUP (RenderWindowsAsIfNeverOpened)
{
  int         wrong = 0 ;
  int         seen = 0 ;
  int         tried = 0 ;
  std::string first ;

  for (int length = 0 ; length <= 5 ; length++)
  {
    std::vector<int> events (length, 0) ;
    do
    {
      Windows without ;
      for (int e : events)
        Do (without, e) ;
      for (int from = 0 ; from <= length ; from++)
      {
        for (int to = from ; to <= length ; to++)
        {
          bool meant = true ;
          bool started = false ;
          for (int i = from ; i < to ; i++)
          {
            started = started || events [i] == evStart || events [i] == evStartRealTime ;
            // these two are the picture's own while it is open
            meant = meant && (started || (events [i] != evShow && events [i] != evClose)) ;
          }
          if (!meant)
            continue ;
          Windows with ;
          for (int i = 0 ; i <= length ; i++)
          {
            if (i == from)
              Do (with, evOpen) ;
            if (i == to && with.Picture () != NULL)
              Do (with, evClose) ;
            if (i < length)
              Do (with, events [i]) ;
            seen += with.Picture () != NULL && (with.RenderOnScreen () || with.PictureOnScreen () == with.Away ()) ;
          }
          tried++ ;
          if (Answers (with) != Answers (without) && wrong++ == 0)
            first = Text (events) + "; open from " + std::to_string (from) + " to " + std::to_string (to) + ": " + Answers (with) + " and not " + Answers (without) ;
        }
      }
    }
    while (length > 0 && Next (&events, evOpen)) ;
  }
  CHECK (tried > 100000) ;
  CHECK_CONTEXT ("%s", first.c_str ()) ;
  CHECK_EQ (wrong, 0) ;
  CHECK_EQ (seen, 0) ;                              // never both, and the picture file's unless the main window has taken it along
}

// A main window that goes and comes back brings back what was there, and nothing else. A render that asks meanwhile gets its
// window when it is back.
TEST_GROUP (RenderWindowsWithMain)
{
  int         wrong = 0 ;
  int         seen = 0 ;
  std::string first ;

  for (int length = 1 ; length <= 5 ; length++)
  {
    std::vector<int> events (length, 0) ;
    do
    {
      bool meant = true ;
      for (int e : events)
        meant = meant && e != evAway && e != evBack && e != evShow ;
      if (!meant)
        continue ;
      Windows without ;
      Windows with ;
      Do (with, evAway) ;
      for (int e : events)
      {
        Do (without, e) ;
        Do (with, e) ;
        seen += with.RenderOnScreen () || with.PictureOnScreen () ;
      }
      Do (with, evBack) ;
      if ((Answers (with) != Answers (without) || with.PictureOnScreen () != without.PictureOnScreen ()) && wrong++ == 0)
        first = Text (events) + ": " + Answers (with) + " and not " + Answers (without) ;
    }
    while (Next (&events, evCount)) ;
  }
  CHECK_CONTEXT ("%s", first.c_str ()) ;
  CHECK_EQ (wrong, 0) ;
  CHECK_EQ (seen, 0) ;
}

// what the user has closed stays closed, for the rest of the render and afterwards, until he has it shown or the next render
// asks for it
TEST_GROUP (RenderWindowsClosed)
{
  int         wrong = 0 ;
  std::string first ;

  for (int length = 1 ; length <= 6 ; length++)
  {
    std::vector<int> events (length, 0) ;
    do
    {
      Windows w ;
      Do (w, evStart) ;
      Do (w, evAsk) ;
      Do (w, evClose) ;
      bool may = false ;
      bool next = false ;
      for (int e : events)
      {
        const bool file = w.Picture () != NULL ;
        Do (w, e) ;
        next = next || e == evStart || e == evStartRealTime ;
        // (the setting that keeps it hidden is only taken back when it was kept hidden, not when it was closed)
        may = may || (e == evShow && !file) || e == evUnkeep || (next && (e == evAsk || e == evAskBehind || e == evAskElsewhere)) ;
        if (w.RenderOnScreen () && !may && wrong++ == 0)
          first = Text (events) ;
      }
    }
    while (Next (&events, evCount)) ;
  }
  CHECK_CONTEXT ("%s", first.c_str ()) ;
  CHECK_EQ (wrong, 0) ;
}

// A real-time render is seen in its window also when the window is to stay hidden while the picture is behind the text, unless
// that is chosen while it runs. In all else it is like any other render, and once another one starts all is as if it had been
// one: one whose picture was behind the text, wherever it really was.
TEST_GROUP (RenderWindowsRealTime)
{
  int         wrong = 0 ;
  int         only = 0 ;
  std::string first ;

  for (int length = 1 ; length <= 6 ; length++)
  {
    std::vector<int> events (length, 0) ;
    do
    {
      Windows w ;
      Windows other ;                               // the same with ordinary renders only
      bool realTime = false ;
      bool chosen = false ;                         // that the window stays hidden, since this render started
      bool stays = false ;                          // the window of the real-time render before, until this one asks for it

      for (int e : events)
      {
        const bool file = w.Picture () != NULL ;
        const bool before = w.RenderShown () ;
        Do (w, e) ;
        Do (other, e == evStartRealTime ? evStart : realTime && !chosen && e == evAskElsewhere ? evAskBehind : e) ;
        if (e == evStart || e == evStartRealTime)
        {
          realTime = e == evStartRealTime ;
          chosen = false ;
          stays = realTime && before ;
        }
        else if (e != evAway && e != evBack && e != evOpen && e != evKeepAgain && !(file && (e == evClose || e == evShow)))
          stays = false ;
        chosen = chosen || e == evKeep ;
        const bool shown = other.RenderShown () || (realTime && ((other.RenderKept () && !chosen) || stays)) ;
        only += shown && !other.RenderShown () ;
        if ((w.RenderShown () != shown || (!realTime && Answers (w) != Answers (other))) && wrong++ == 0)
          first = Text (events) + ": " + Answers (w) + "; with an ordinary render " + Answers (other) ;
      }
    }
    while (Next (&events, evCount)) ;
  }
  CHECK (only > 10000) ;
  CHECK_CONTEXT ("%s", first.c_str ()) ;
  CHECK_EQ (wrong, 0) ;
}

TEST_GROUP (RenderWindowsStories)
{
  // no render yet: nothing
  CHECK (!OnScreen ({})) ;
  CHECK (!OnScreen ({ evBack })) ;
  // it comes when the scene has been parsed, and not before
  CHECK (!OnScreen ({ evStart })) ;
  CHECK (OnScreen ({ evStart, evAsk })) ;
  // the next render has the window that is there; a new window waits for its render
  CHECK (OnScreen ({ evStart, evAsk, evStart })) ;
  CHECK (!OnScreen ({ evStart, evAsk, evStart, evGone })) ;
  CHECK (OnScreen ({ evStart, evAsk, evStart, evGone, evAsk })) ;

  CHECK_CONTEXT ("an animation, closed while the second frame is rendered") ;
  CHECK (!OnScreen ({ evStart, evAsk, evAsk, evClose, evAsk, evAsk, evAsk })) ;
  CHECK (OnScreen ({ evStart, evAsk, evAsk, evClose, evAsk, evShow })) ;
  CHECK (OnScreen ({ evStart, evAsk, evAsk, evClose, evAsk, evShow, evAsk })) ;
  CHECK (!OnScreen ({ evStart, evAsk, evAsk, evClose, evAsk, evStart })) ;
  CHECK (OnScreen ({ evStart, evAsk, evAsk, evClose, evAsk, evStart, evAsk })) ;

  CHECK_CONTEXT ("the main window minimized during an animation") ;
  CHECK (!OnScreen ({ evStart, evAsk, evAway, evAsk, evAsk })) ;
  CHECK (OnScreen ({ evStart, evAsk, evAway, evAsk, evAsk, evBack })) ;
  CHECK_CONTEXT ("... and before the scene has been parsed") ;
  CHECK (!OnScreen ({ evStart, evAway, evAsk })) ;
  CHECK (OnScreen ({ evStart, evAway, evAsk, evBack })) ;

  CHECK_CONTEXT ("closed, then the main window is made larger, or restored") ;
  CHECK (!OnScreen ({ evStart, evAsk, evClose, evBack })) ;
  CHECK (!OnScreen ({ evStart, evAsk, evClose, evAway, evBack })) ;

  CHECK_CONTEXT ("its picture is behind the text instead") ;
  CHECK (!OnScreen ({ evStart, evAskBehind })) ;
  CHECK (!OnScreen ({ evStart, evAskBehind, evAskBehind, evAway, evBack })) ;
  CHECK (!OnScreen ({ evStart, evAskBehind, evStart, evAskBehind })) ;
  CHECK (OnScreen ({ evStart, evAskBehind, evUnkeep })) ;
  CHECK (OnScreen ({ evStart, evAskBehind, evStart, evAsk })) ;
  CHECK (OnScreen ({ evStart, evAskBehind, evAsk })) ;                      // (another file has come into view: the next frame shows it)
  CHECK (!OnScreen ({ evStart, evAsk, evKeep })) ;
  CHECK (OnScreen ({ evStart, evAsk, evKeep, evUnkeep })) ;
  // shown by the user it stays, though the next frames ask as before
  CHECK (OnScreen ({ evStart, evAskBehind, evShow, evAskBehind, evAskBehind })) ;
  CHECK (OnScreen ({ evStart, evAskBehind, evShow, evAway, evAskBehind, evBack })) ;

  CHECK_CONTEXT ("a real-time render is seen in the window all the same") ;
  CHECK (!OnScreen ({ evStart, evAskBehind, evStartRealTime })) ;           // (not before it has something to show)
  CHECK (OnScreen ({ evStart, evAskBehind, evStartRealTime, evAskBehind })) ;
  CHECK (OnScreen ({ evStart, evAskBehind, evClose, evStartRealTime, evAskBehind })) ;
  // the window stays for the next one of its kind, and goes when an ordinary render starts
  CHECK (OnScreen ({ evStartRealTime, evAskBehind, evStartRealTime })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskBehind, evStart })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskBehind, evStart, evAskBehind })) ;
  CHECK (OnScreen ({ evStartRealTime, evAskBehind, evStart, evAsk })) ;
  // that is so wherever its picture is, and an ordinary render then asks for itself
  CHECK (OnScreen ({ evStartRealTime, evAskElsewhere })) ;
  CHECK (OnScreen ({ evStartRealTime, evAskElsewhere, evStartRealTime })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskElsewhere, evStart })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskElsewhere, evStart, evAskBehind })) ;
  CHECK (OnScreen ({ evStartRealTime, evAskElsewhere, evStart, evAskElsewhere })) ;
  CHECK (OnScreen ({ evStart, evAskElsewhere, evStart, evAskBehind })) ;    // (the window of an ordinary render stays)
  // the window that was there before the real-time render stays after it
  CHECK (OnScreen ({ evStart, evAsk, evStartRealTime, evAskElsewhere, evStart, evAskBehind })) ;
  // closed or hidden by the user while it runs it stays so
  CHECK (!OnScreen ({ evStartRealTime, evAskBehind, evClose, evAskBehind })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskBehind, evKeep, evAskBehind })) ;
  // that the picture is behind the text again is no wish to hide it: it goes when an ordinary render starts
  CHECK (OnScreen ({ evStartRealTime, evAskBehind, evUnkeep, evKeepAgain })) ;
  CHECK (OnScreen ({ evStartRealTime, evAsk, evKeepAgain, evAskBehind })) ;
  CHECK (!OnScreen ({ evStartRealTime, evAskBehind, evUnkeep, evKeepAgain, evStart })) ;
  CHECK (!OnScreen ({ evStart, evAsk, evKeepAgain })) ;
  // and it stays for an ordinary render when the user has had it shown, or wants it to be hidden no more
  CHECK (OnScreen ({ evStartRealTime, evAskBehind, evShow, evStart, evAskBehind })) ;
  CHECK (OnScreen ({ evStartRealTime, evAskBehind, evUnkeep, evStart })) ;

  CHECK_CONTEXT ("shown from the icon beside the clock, while the main window is there") ;
  CHECK (OnScreen ({ evStart, evAsk, evAway, evShow, evAsk })) ;
  CHECK (OnScreen ({ evStart, evAsk, evAway, evShow, evAsk, evBack })) ;

  CHECK_CONTEXT ("a picture file: what is chosen for the picture behind the text meanwhile is the render window's") ;
  Windows w ;
  Do (w, evStart) ;
  Do (w, evAsk) ;
  Do (w, evOpen) ;
  CHECK (w.PictureOnScreen () && !w.RenderOnScreen () && w.RenderShown () && !w.RenderKept ()) ;
  Do (w, evKeep) ;
  CHECK (w.PictureOnScreen () && !w.RenderShown () && w.RenderKept ()) ;
  Do (w, evClose) ;
  CHECK (!w.PictureOnScreen () && !w.RenderOnScreen () && w.RenderKept ()) ;
  Do (w, evOpen) ;
  Do (w, evUnkeep) ;
  CHECK (w.PictureOnScreen () && !w.RenderOnScreen ()) ;
  Do (w, evClose) ;
  CHECK (w.RenderOnScreen ()) ;
  // the X of the picture file closes that, and its own X the render window
  Do (w, evClose) ;
  CHECK (!w.RenderOnScreen ()) ;
}

TEST_GROUP (RenderWindowsKeyboard)
{
  Windows w ;

  // the setting decides
  w.RenderStarts (false, false) ;
  CHECK (!w.TakesKeyboard (false)) ;
  CHECK (w.TakesKeyboard (true)) ;
  // the window that was in front had the keyboard: the next one takes it over, once
  w.RenderStarts (true, false) ;
  CHECK (w.TakesKeyboard (false)) ;
  CHECK (!w.TakesKeyboard (false)) ;
  // not after a key or a click somewhere else, unless the setting says so
  w.RenderStarts (true, false) ;
  w.UserInput () ;
  CHECK (!w.TakesKeyboard (false)) ;
  CHECK (w.TakesKeyboard (true)) ;
  // and not in a later render
  w.RenderStarts (true, false) ;
  w.RenderStarts (false, false) ;
  CHECK (!w.TakesKeyboard (false)) ;
}
