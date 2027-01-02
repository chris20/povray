//******************************************************************************
///
/// @file tests/windows/test_changedlines.cpp
///
/// Unit tests for where the lines of a text are after another program has changed it (windows/cmedit/changedlines.cpp).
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

#include "cmedit/changedlines.h"

#include <stdlib.h>

#include <map>
#include <string>
#include <vector>

#include "check.h"

namespace
{

// a text with a line for each letter
std::string LineEach (const std::string &Letters)
{
  std::string s ;

  for (size_t i = 0 ; i < Letters.size () ; i++)
    s += (i == 0 ? "" : "\n") + std::string (1, Letters [i]) ;
  return (s) ;
}

// the numbers of the lines, those that are gone with a minus sign
std::string Numbers (const std::vector<TLineNow> &Lines)
{
  std::string s ;

  for (const TLineNow &line : Lines)
    s += (line.Gone ? "-" : "") + std::to_string (line.Line) ;
  return (s) ;
}

} // namespace

TEST_GROUP (LinesOfAChangedText)
{
  static const struct
  {
    const char  *What ;
    const char  *Before ;                           // each letter is a line
    const char  *Now ;
    const char  *Lines ;
  } cases [] =
  {
    { "nothing has changed",                      "abcdef",     "abcdef",         "012345" },
    { "new lines in front",                       "abcdef",     "xyabcdef",       "234567" },
    { "new lines at the end",                     "abc",        "abcxy",          "012" },
    { "new lines in the middle",                  "abcd",       "abxycd",         "0145" },
    { "lines are gone in front",                  "abcdef",     "cdef",           "-0-00123" },
    { "lines are gone at the end",                "abcdef",     "abc",            "012-2-2-2" },
    { "lines are gone in the middle",             "abcdef",     "abef",           "01-2-223" },
    { "a line has another text",                  "abcde",      "abXde",          "01234" },
    { "two lines have become one",                "abcdef",     "abXef",          "012-334" },
    { "one line has become two",                  "abcde",      "abXYde",         "01245" },
    { "changes in two places",                    "abcdefgh",   "xabcdYfgh",      "12345678" },
    { "changes in three places",                  "abcdefghi",  "abXYcdefgi",     "0145678-99" },
    { "lines that are there several times",       "a}b}c}d}",   "xxa}b}c}e}",     "23456789" },
    { "nothing but such lines, and more of them", "}}}}",       "}}}}}}",         "0123" },
    { "a line has moved down",                    "abcdef",     "bcdeaf",         "-001235" },
    { "a line has moved up",                      "abcdef",     "aebcdf",         "0234-55" },
    { "another text",                             "abc",        "xy",             "01-1" },
    { "no text any more",                         "abc",        "",               "0-0-0" },
    { "there was no text",                        "",           "abc",            "0" },
    { "neither before nor now",                   "",           "",               "0" },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("%s", cases [i].What) ;
    CHECK_EQ (Numbers (LinesNow (LineEach (cases [i].Before), LineEach (cases [i].Now))), std::string (cases [i].Lines)) ;
  }

  CHECK_CONTEXT ("another kind of line ends") ;
  CHECK_EQ (Numbers (LinesNow ("a\r\nb\r\nc\r\n", "x\na\nb\nc\n")), std::string ("1234")) ;
  CHECK_EQ (Numbers (LinesNow ("a\nb\nc", "x\ra\rb\rc")), std::string ("123")) ;
  CHECK_EQ (Numbers (LinesNow ("a\r\n\r\nb", "x\r\na\r\n\r\nb")), std::string ("123")) ;

  CHECK_CONTEXT ("indented in another way") ;
  CHECK_EQ (Numbers (LinesNow ("sphere {\n\t0, 1\n\tpigment { Red }\n}", "// new\nsphere  {\n    0, 1  \n    pigment {Red}\n}\n")),
            std::string ("1234")) ;
}

// Lines that differ from each other are found again whatever is added and taken away around them.
TEST_GROUP (LinesOfRandomChanges)
{
  unsigned int  seed = 20261231 ;
  auto          dice = [&seed] (int Sides)
  {
    seed = seed * 1103515245u + 12345u ;
    return ((int) ((seed >> 16) % Sides)) ;
  } ;
  int           moved = 0, gone = 0 ;

  for (int run = 0 ; run < 2000 ; run++)
  {
    const int           count = 1 + dice (40), keep = 1 + dice (9), add = dice (6) ;
    std::string         before, now ;
    std::vector<int>    expected ;                  // -1: gone
    int                 lines = 0 ;

    for (int i = 0 ; i < count ; i++)
    {
      const std::string text = "line " + std::to_string (i) ;

      before += (i == 0 ? "" : "\n") + text ;
      for (int n = dice (10) < add ? 1 + dice (3) : 0 ; n > 0 ; n--)
        now += (lines++ == 0 ? "" : "\n") + std::string (dice (2) == 0 ? "}" : "new " + std::to_string (lines)) ;
      if (dice (10) < keep)
      {
        expected.push_back (lines) ;
        now += (lines++ == 0 ? "" : "\n") + text ;
      }
      else
        expected.push_back (-1) ;
    }
    if (lines == 0)
      lines = 1 ;                                   // the one line of an empty text

    const std::vector<TLineNow> found = LinesNow (before, now) ;

    CHECK_CONTEXT ("run %d", run) ;
    CHECK_EQ (found.size (), expected.size ()) ;
    if (found.size () != expected.size ())
      return ;
    for (int i = 0 ; i < count ; i++)
    {
      CHECK (found [i].Line >= 0 && found [i].Line < lines) ;
      CHECK (i == 0 || found [i].Line >= found [i - 1].Line) ;    // the order stays
      if (expected [i] >= 0)
      {
        CHECK_EQ (found [i].Line, expected [i]) ;
        CHECK (!found [i].Gone) ;
        moved += expected [i] != i ;
      }
      else
        gone++ ;
    }
  }
  CHECK (moved > 10000) ;
  CHECK (gone > 10000) ;
}
