//******************************************************************************
///
/// @file windows/pvrendertime.h
///
/// How long a render has taken and how fast it is, for the status line and the messages.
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

#ifndef POVRAY_WINDOWS_PVRENDERTIME_H
#define POVRAY_WINDOWS_PVRENDERTIME_H

#include <string>

namespace povwin
{

// How long a render has taken, without the time for which it was paused: in milliseconds, and right however long the render takes and
// the program has been running.
class RenderTime
{
public:
  typedef long long (*Clock) (void) ;               // milliseconds since some moment

  static long long Now (void) ;                     // the computer's clock

  explicit RenderTime (Clock TheClock = Now) : Time (TheClock) { }

  void Start (void) ;                               // a render begins: from 0, and not paused
  void Pause (void) ;                               // until Resume; if it is paused already nothing happens
  void Resume (void) ;
  long long Taken (void) const ;

private:
  Clock         Time ;
  long long     Began = 0 ;
  long long     PausedAt = 0 ;
  long long     Pauses = 0 ;                        // those that are over
  bool          Paused = false ;
} ;

// "12d 03h 04m 05s"
std::string ElapsedText (long long Seconds) ;

// For a sentence, and no more exact than that needs: "2 hours and 14 minutes", "1 day", "40 seconds".
std::string TimeInWords (long long Seconds) ;

// The speed as the status line shows it: in pixels per second (PPS), or per minute (PPM) or hour (PPH) if they are few. In the first
// second it is not known.
std::string SpeedText (unsigned long long Pixels, long long Seconds) ;

// What the tooltip says about that part of the status line, which can also have "PAUSED"; empty if there is nothing to say.
std::string SpeedInWords (const std::string &Shown) ;

}

#endif
