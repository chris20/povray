//******************************************************************************
///
/// @file windows/pvrendertime.cpp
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

#include "pvrendertime.h"

#include <stdio.h>

#include <chrono>

namespace povwin
{

long long RenderTime::Now (void)
{
  // (clock () has 32 bits here: it ends after the program's first 24.8 days)
  return (std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now ().time_since_epoch ()).count ()) ;
}

void RenderTime::Start (void)
{
  Began = Time () ;
  Pauses = 0 ;
  Paused = false ;
}

void RenderTime::Pause (void)
{
  if (Paused)
    return ;
  PausedAt = Time () ;
  Paused = true ;
}

void RenderTime::Resume (void)
{
  if (Paused)
    Pauses += Time () - PausedAt ;
  Paused = false ;
}

long long RenderTime::Taken (void) const
{
  return ((Paused ? PausedAt : Time ()) - Began - Pauses) ;
}

std::string ElapsedText (long long Seconds)
{
  char        str [80] ;

  snprintf (str, sizeof (str), "%lldd %02lldh %02lldm %02llds", Seconds / 86400, Seconds % 86400 / 3600, Seconds % 3600 / 60, Seconds % 60) ;
  return (str) ;
}

std::string TimeInWords (long long Seconds)
{
  const long long   numbers [] = { Seconds / 86400, Seconds % 86400 / 3600, Seconds % 3600 / 60, Seconds % 60 } ;
  const char        *names [] = { "day", "hour", "minute", "second" } ;
  int               first = 0 ;

  while (first < 3 && numbers [first] == 0)
    first++ ;
  auto words = [&] (int i) { return (std::to_string (numbers [i]) + " " + names [i] + (numbers [i] == 1 ? "" : "s")) ; } ;
  return (first < 2 && numbers [first + 1] != 0 ? words (first) + " and " + words (first + 1) : words (first)) ;
}

std::string SpeedText (unsigned long long Pixels, long long Seconds)
{
  if (Seconds <= 0)
    return ("??? PPS") ;
  const unsigned long long seconds = (unsigned long long) Seconds ;
  if (Pixels / seconds >= 5)
    return (std::to_string (Pixels / seconds) + " PPS") ;
  if (Pixels * 60 / seconds >= 5)
    return (std::to_string (Pixels * 60 / seconds) + " PPM") ;
  return (std::to_string (Pixels * 3600 / seconds) + " PPH") ;
}

std::string SpeedInWords (const std::string &Shown)
{
  const size_t      begin = Shown.find_first_not_of ('\t') ;       // (a tab puts a text into the middle of its part of the line)
  const std::string shown = begin == std::string::npos ? "" : Shown.substr (begin) ;
  const std::string number = shown.substr (0, shown.find (' ')) ;
  const std::string unit = shown.substr (number.size ()) ;

  if (shown == "PAUSED")
    return ("The render is paused") ;
  if (number == "???")
    return ("The speed is not known yet") ;
  for (const char *per : { "second", "minute", "hour" })
    if (unit == std::string (" PP") + (char) (per [0] - 'a' + 'A'))
      return (number + (number == "1" ? " pixel per " : " pixels per ") + per) ;
  return ("") ;
}

}
