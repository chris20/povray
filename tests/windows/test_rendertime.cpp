//******************************************************************************
///
/// @file tests/windows/test_rendertime.cpp
///
/// Unit tests for how long a render has taken and how fast it is (windows/pvrendertime.cpp).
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

#include <windows.h>

#include <string.h>

#include "check.h"

using namespace povwin ;

namespace
{

const long long Second = 1000 ;
const long long Hour = 3600 * Second ;
const long long Day = 24 * Hour ;

long long       Clock ;                             // what the clock says
long long ReadClock (void) { return (Clock) ; }

} // namespace

TEST_GROUP (RenderTimeTaken)
{
  // s: a render starts; p, r: it is paused, and goes on; a digit: so many hours pass, d: a day, m: thirty days
  static const struct
  {
    const char  *Events ;
    long long   Taken ;
  } cases [] =
  {
    { "s",            0 },
    { "s3",           3 * Hour },
    { "2s3",          3 * Hour },
    { "s3p2",         3 * Hour },
    { "s3p2r",        3 * Hour },
    { "s3p2r1",       4 * Hour },
    { "s3p2r1p5r1",   5 * Hour },
    { "s3p2p2r1",     4 * Hour },                       // a second pause within the first one changes nothing
    { "s3r1",         4 * Hour },                       // nor does going on without a pause
    { "s3p2r1r1",     5 * Hour },
    { "s3p2s1",       1 * Hour },                       // the next render has nothing of the last one
    { "s3p2rs1",      1 * Hour },
    // longer than 24.8 days: so many milliseconds do not fit into 31 bits
    { "smd",          31 * Day },
    { "ms3",          3 * Hour },
    { "mms3p2r1",     4 * Hour },
    { "smpmr3",       30 * Day + 3 * Hour },
    { "smm",          60 * Day },                       // nor these into 32
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    RenderTime  time (ReadClock) ;

    CHECK_CONTEXT ("%s", cases [i].Events) ;
    Clock = 12345 ;
    for (const char *s = cases [i].Events ; *s != '\0' ; s++)
      switch (*s)
      {
        case 's' : time.Start () ;       break ;
        case 'p' : time.Pause () ;       break ;
        case 'r' : time.Resume () ;      break ;
        case 'd' : Clock += Day ;        break ;
        case 'm' : Clock += 30 * Day ;   break ;
        default :  Clock += (*s - '0') * Hour ;
      }
    CHECK_EQ (time.Taken (), cases [i].Taken) ;
  }
}

TEST_GROUP (RenderTimeOfTheComputer)
{
  // it goes with the computer's clock, and in milliseconds
  const long long begin = RenderTime::Now () ;
  const ULONGLONG ticks = GetTickCount64 () ;
  RenderTime      time ;

  time.Start () ;
  while (GetTickCount64 () - ticks < 60)
    Sleep (5) ;
  const long long took = RenderTime::Now () - begin ;
  CHECK (took >= 30 && took < 2000) ;
  CHECK (time.Taken () >= 30 && time.Taken () <= took + 1) ;
  // it has room: what it says does not depend on how long the program has been running
  CHECK_EQ (sizeof (RenderTime::Now ()), (size_t) 8) ;
}

TEST_GROUP (RenderTimeText)
{
  static const struct
  {
    long long   Seconds ;
    const char  *Text ;
  } cases [] =
  {
    { 0,                             "0d 00h 00m 00s" },
    { 59,                            "0d 00h 00m 59s" },
    { 3600 + 120 + 3,                "0d 01h 02m 03s" },
    { 86399,                         "0d 23h 59m 59s" },
    { 86400,                         "1d 00h 00m 00s" },
    { 25 * 86400 + 12 * 3600 + 1,    "25d 12h 00m 01s" },
    { 100000ll * 86400,              "100000d 00h 00m 00s" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
    CHECK_EQ (ElapsedText (cases [i].Seconds), std::string (cases [i].Text)) ;
}

// for a sentence: the largest unit, and the next one below it if there is any of that; minutes are exact enough
TEST_GROUP (RenderTimeInWords)
{
  static const struct
  {
    long long   Seconds ;
    const char  *Text ;
  } cases [] =
  {
    { 0,                             "0 seconds" },
    { 1,                             "1 second" },
    { 59,                            "59 seconds" },
    { 60,                            "1 minute" },
    { 119,                           "1 minute" },
    { 900,                           "15 minutes" },
    { 3599,                          "59 minutes" },
    { 3600,                          "1 hour" },
    { 3659,                          "1 hour" },
    { 3660,                          "1 hour and 1 minute" },
    { 2 * 3600 + 14 * 60 + 30,       "2 hours and 14 minutes" },
    { 86399,                         "23 hours and 59 minutes" },
    { 86400,                         "1 day" },
    { 86400 + 59 * 60,               "1 day" },
    { 3 * 86400 + 3600,              "3 days and 1 hour" },
    { 25 * 86400 + 12 * 3600 + 1,    "25 days and 12 hours" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%lld seconds", cases [i].Seconds) ;
    CHECK_EQ (TimeInWords (cases [i].Seconds), std::string (cases [i].Text)) ;
  }
}

TEST_GROUP (RenderSpeed)
{
  static const struct
  {
    unsigned long long  Pixels ;
    long long           Seconds ;
    const char          *Text ;
    const char          *Words ;
  } cases [] =
  {
    { 1000,        0,             "??? PPS",  "The speed is not known yet" },
    { 1000,        1,             "1000 PPS", "1000 pixels per second" },
    { 50,          10,            "5 PPS",    "5 pixels per second" },
    { 49,          10,            "294 PPM",  "294 pixels per minute" },
    { 50,          600,           "5 PPM",    "5 pixels per minute" },
    { 49,          600,           "294 PPH",  "294 pixels per hour" },
    { 1,           3600,          "1 PPH",    "1 pixel per hour" },
    { 0,           3600,          "0 PPH",    "0 pixels per hour" },
    // a render of days: 1920x1080 pixels in 30, 7680x4320 in 100, and a very large picture
    { 2073600,     30 * 86400ll,  "48 PPM",   "48 pixels per minute" },
    { 200000,      30 * 86400ll,  "277 PPH",  "277 pixels per hour" },
    { 33177600,    100 * 86400ll, "230 PPM",  "230 pixels per minute" },
    { 2073600,     330 * 86400ll, "261 PPH",  "261 pixels per hour" },
    { 10000000000, 1000,          "10000000 PPS", "10000000 pixels per second" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%llu pixels in %lld s", cases [i].Pixels, cases [i].Seconds) ;
    CHECK_EQ (SpeedText (cases [i].Pixels, cases [i].Seconds), std::string (cases [i].Text)) ;
    CHECK_EQ (SpeedInWords (cases [i].Text), std::string (cases [i].Words)) ;
  }

  CHECK_CONTEXT ("what the status line can have besides") ;
  CHECK_EQ (SpeedInWords ("\t48 PPM"), std::string ("48 pixels per minute")) ;    // it is in the middle of its part
  CHECK_EQ (SpeedInWords ("\tPAUSED"), std::string ("The render is paused")) ;
  CHECK_EQ (SpeedInWords ("\t"), std::string ("")) ;
  CHECK_EQ (SpeedInWords (""), std::string ("")) ;
}
