//******************************************************************************
///
/// @file tests/windows/test_msgparts.cpp
///
/// Tests of the parts of the lines of a render's block in the message pane
/// (windows/pvmsgparts.cpp).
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

// The lines below are the forms the front end prints (source/frontend/renderfrontend.cpp: the option echoes, the
// statistics, the times) and what the host says about a render (windows/pvengine.cpp), with values filled in. Every
// expected line is written as its pieces, each with the part it is to be, so that a text and what is expected of it
// cannot get out of step.

#include <windows.h>

#include <string.h>

#include <initializer_list>
#include <string>
#include <vector>

#include "pvmsgparts.h"

#include "check.h"

using namespace povwin ;

namespace
{

// one letter per part: - plain, V value, O on, F off, Q quiet, L leader, T title, G good, C caution, B bad
const char Letters [] = "-VOFQLTGCB" ;

struct Piece
{
  const char  *Text ;
  char        Part ;
} ;

// The letter of the part of every byte of a text of Length bytes, from its runs; what lies beyond the runs is plain.
// A run that the rules do not allow shows: ! in front of an empty one, ? for a part that is none, and runs that are
// longer than the text make the result longer than the text.
std::string MaskOf (size_t length, const std::vector<MessagePaneRun> &runs)
{
  std::string mask ;

  for (size_t i = 0 ; i < runs.size () ; i++)
  {
    if (runs [i].Length == 0)
      mask += '!' ;
    mask.append (runs [i].Length, runs [i].Part >= mppPlain && runs [i].Part < mppCount ? Letters [runs [i].Part] : '?') ;
  }
  if (mask.size () < length)
    mask.append (length - mask.size (), '-') ;
  return (mask) ;
}

// a line made of the pieces is read in Context, and every piece is to be the part it says
void Line (MessageLineContext context, std::initializer_list<Piece> pieces)
{
  std::string                 text ;
  std::string                 expected ;
  std::vector<MessagePaneRun> runs ;
  MessagePaneRun              left = { 3, mppBad } ;

  for (const Piece &p : pieces)
  {
    text += p.Text ;
    expected.append (strlen (p.Text), p.Part) ;
  }
  runs.push_back (left) ;                           // what an earlier call left there: the function empties it first
  MessageLineRuns (context, text.data (), text.size (), &runs) ;
  CHECK_CONTEXT ("\"%s\"", text.c_str ()) ;
  CHECK_EQ (MaskOf (text.size (), runs), expected) ;
}

// the header of a render's block is to be the pieces, each the part it says
void Header (const char *clock, const char *scene, unsigned width, unsigned height, int warnings, int errors,
             const char *outcome, MessagePanePart how, std::initializer_list<Piece> pieces)
{
  std::string                 text ;
  std::string                 expected ;
  std::vector<MessagePaneRun> runs ;
  MessagePaneRun              left = { 3, mppOff } ;

  for (const Piece &p : pieces)
  {
    text += p.Text ;
    expected.append (strlen (p.Text), p.Part) ;
  }
  runs.push_back (left) ;
  std::string got = MessageRenderHeader (clock, scene, width, height, warnings, errors, outcome, how, &runs) ;
  CHECK_CONTEXT ("the header \"%s\"", text.c_str ()) ;
  CHECK_EQ (got, text) ;
  CHECK_EQ (MaskOf (got.size (), runs), expected) ;
  // and without runs asked for, the same text
  CHECK_EQ (MessageRenderHeader (clock, scene, width, height, warnings, errors, outcome, how, NULL), text) ;
}

}

//------------------------------------------------------------------------------------------------------------------------

// The echoes of options: "Parser Options", "Render Options", "Image Output Options", "Information Output Options" and
// "Animation Options".
TEST_GROUP (MessagePartsOptions)
{
  // a name, points, a switch
  Line (mlcOptions, { { "  Remove bounds", '-' }, { "........", 'L' }, { "On", 'O' }, { " ", '-' } }) ;
  Line (mlcOptions, { { "  Split unions", '-' }, { ".........", 'L' }, { "Off", 'F' } }) ;
  Line (mlcOptions, { { "  Antialiasing", '-' }, { ".........", 'L' }, { "Off", 'F' } }) ;
  Line (mlcOptions, { { "  All Streams to console", '-' }, { "..........", 'L' }, { "On", 'O' }, { " ", '-' } }) ;
  // a name, a colon, a value
  Line (mlcOptions, { { "  Input file: ", '-' }, { "C:\\scenes\\test.pov", 'V' } }) ;
  Line (mlcOptions, { { "  Quality:  ", '-' }, { "9", 'V' } }) ;
  Line (mlcOptions, { { "  Frame Step:           ", '-' }, { "1", 'V' } }) ;
  Line (mlcOptions, { { "  Output file: ", '-' }, { "Disabled", 'F' } }) ;
  // a value that is not a switch
  Line (mlcOptions, { { "  Dithering", '-' }, { "............", 'L' }, { "Floyd-Steinberg", 'V' } }) ;
  Line (mlcOptions, { { "  Mode", '-' }, { "....", 'L' }, { "Online", 'V' } }) ;
  Line (mlcOptions, { { "  Mode", '-' }, { "....", 'L' }, { "ON", 'V' } }) ;
  // more than one item in a line
  Line (mlcOptions, { { "  Bounding boxes", '-' }, { ".......", 'L' }, { "On", 'O' }, { "   Bounding threshold: ", '-' }, { "3", 'V' } }) ;
  Line (mlcOptions, { { "  Vista Buffer", '-' }, { ".........", 'L' }, { "On", 'O' }, { "   Draw Vista Buffer", '-' }, { "....", 'L' }, { "Off", 'F' } }) ;
  Line (mlcOptions, { { "  Initial Frame:        ", '-' }, { "1", 'V' }, { "  Final Frame:       ", '-' }, { "10", 'V' } }) ;
  Line (mlcOptions, { { "  Initial Clock:    ", '-' }, { "0.000", 'V' }, { "  Final Clock:    ", '-' }, { "1.000", 'V' } }) ;
  Line (mlcOptions, { { "  Cyclic Animation", '-' }, { ".....", 'L' }, { "Off", 'F' }, { "  Field render", '-' }, { ".........", 'L' }, { "Off", 'F' },
                      { "  Odd lines/frames", '-' }, { ".....", 'L' }, { "Off", 'F' } }) ;
  // a remark in parentheses after the value, the numbers in it values
  Line (mlcOptions, { { "  Antialiasing", '-' }, { ".........", 'L' }, { "On", 'O' }, { "  ", '-' }, { "(Method ", 'Q' }, { "2", 'V' },
                      { ", Threshold ", 'Q' }, { "0.300", 'V' }, { ", Depth ", 'Q' }, { "3", 'V' }, { ", Jitter ", 'Q' }, { "1.00", 'V' },
                      { ", Gamma ", 'Q' }, { "2.50", 'V' }, { ")", 'Q' } }) ;
  Line (mlcOptions, { { "  Antialiasing", '-' }, { ".........", 'L' }, { "On", 'O' }, { "  ", '-' }, { "(Method ", 'Q' }, { "1", 'V' },
                      { ", Threshold ", 'Q' }, { "0.300", 'V' }, { ", Depth ", 'Q' }, { "3", 'V' }, { ", Jitter Off, Gamma ", 'Q' },
                      { "2.50", 'V' }, { ")", 'Q' } }) ;
  Line (mlcOptions, { { "  Image resolution", '-' }, { ".....", 'L' }, { "800 by 600", 'V' }, { " ", '-' }, { "(rows ", 'Q' }, { "1", 'V' },
                      { " to ", 'Q' }, { "600", 'V' }, { ", columns ", 'Q' }, { "1", 'V' }, { " to ", 'Q' }, { "800", 'V' }, { ")", 'Q' },
                      { ".", '-' } }) ;
  Line (mlcOptions, { { "  Graphic display", '-' }, { "......", 'L' }, { "On", 'O' }, { "  ", '-' }, { "(gamma: sRGB)", 'Q' } }) ;
  Line (mlcOptions, { { "  Graphic display", '-' }, { "......", 'L' }, { "On", 'O' }, { "  ", '-' }, { "(gamma: ", 'Q' }, { "2.2", 'V' }, { ")", 'Q' } }) ;
  Line (mlcOptions, { { "  Mosaic preview", '-' }, { ".......", 'L' }, { "On", 'O' }, { "  ", '-' }, { "(pixel sizes ", 'Q' }, { "8", 'V' },
                      { " to ", 'Q' }, { "2", 'V' }, { ")", 'Q' } }) ;
  Line (mlcOptions, { { "  Clock value:    ", '-' }, { "0.000", 'V' }, { "  ", '-' }, { "(Animation off)", 'Q' } }) ;
  Line (mlcOptions, { { "  Input file: ", '-' }, { "scene.pov", 'V' }, { " ", '-' }, { "(compatible to version ", 'Q' }, { "3.70", 'V' }, { ")", 'Q' } }) ;
  // a parenthesis that does not end the item is part of the value: a path
  Line (mlcOptions, { { "  Output file", '-' }, { "..........", 'L' }, { "C:\\Program Files (x86)\\out\\test.png, 24 bpp PNG", 'V' } }) ;
  Line (mlcOptions, { { "  Input file: ", '-' }, { "C:\\scenes\\first (copy).pov", 'V' } }) ;
  Line (mlcOptions, { { "  Input file: ", '-' }, { "C:\\scenes\\never (closed", 'V' } }) ;
  // a name with nothing after it, and a line that is no item
  Line (mlcOptions, { { "  Library paths:", '-' } }) ;
  Line (mlcOptions, { { "  Name", '-' }, { ".....", 'L' } }) ;
  Line (mlcOptions, { { "  Something that is no option", '-' } }) ;
  Line (mlcOptions, { { "", '-' } }) ;
  Line (mlcOptions, { { "      ", '-' } }) ;
  // a library path: indented by four blanks or more, no name and value
  Line (mlcOptions, { { "    ", '-' }, { "C:\\Program Files\\POV-Ray\\v3.8\\include", 'V' } }) ;
  Line (mlcOptions, { { "    ", '-' }, { "\\\\server\\share\\include files", 'V' } }) ;
}

// Statistics: "Parser Statistics" and "Render Statistics".
TEST_GROUP (MessagePartsStatistics)
{
  Line (mlcStatistics, { { "Finite Objects:            ", '-' }, { "3", 'V' } }) ;
  Line (mlcStatistics, { { "Total:                     ", '-' }, { "5", 'V' } }) ;
  Line (mlcStatistics, { { "Pixels:           ", '-' }, { "480000", 'V' }, { "   Samples:          ", '-' }, { "480000", 'V' },
                         { "   Smpls/Pxl: ", '-' }, { "1.00", 'V' } }) ;
  Line (mlcStatistics, { { "Pixels:           ", '-' }, { "480000", 'V' }, { "   Samples:               ", '-' }, { "0", 'V' },
                         { "   Smpls/Pxl: -", '-' } }) ;
  Line (mlcStatistics, { { "Rays:             ", '-' }, { "500000", 'V' }, { "   Saved:                ", '-' }, { "0", 'V' },
                         { "   Max Level: ", '-' }, { "5", 'V' }, { "/", '-' }, { "5", 'V' } }) ;
  // a table: its heading, and a row of it
  Line (mlcStatistics, { { "Ray->Shape Intersection          Tests       Succeeded  Percentage", '-' } }) ;
  Line (mlcStatistics, { { "Box                               ", '-' }, { "1234", 'V' }, { "             ", '-' }, { "567", 'V' }, { "     ", '-' },
                         { "45.95", 'V' } }) ;
  Line (mlcStatistics, { { "CSG Intersection                    ", '-' }, { "12", 'V' }, { "               ", '-' }, { "3", 'V' }, { "     ", '-' },
                         { "25.00", 'V' } }) ;
  // a number in parentheses after a value, a percent sign directly after one, a unit
  Line (mlcStatistics, { { "Radiosity samples calculated:            ", '-' }, { "1500", 'V' }, { " (", '-' }, { "12.50", 'V' }, { " %)", '-' } }) ;
  Line (mlcStatistics, { { "BSP Max Depth Stopped Nodes:          ", '-' }, { "12", 'V' }, { " (", '-' }, { "3.5%", 'V' }, { ")   Objects/Node:       ", '-' },
                         { "1.25", 'V' } }) ;
  Line (mlcStatistics, { { "Crackle Cache Hits:                ", '-' }, { "123", 'V' }, { " (  ", '-' }, { "5", 'V' }, { " percent)", '-' } }) ;
  Line (mlcStatistics, { { "Peak memory used:          ", '-' }, { "1048576", 'V' }, { " bytes", '-' } }) ;
  Line (mlcStatistics, { { "Total Alloc calls:              ", '-' }, { "42", 'V' }, { "         Free calls:             ", '-' }, { "40", 'V' } }) ;
  // a number that is a word of a label is not a value
  Line (mlcStatistics, { { "Radiosity blocks passed test 0:          ", '-' }, { "12345", 'V' }, { " (", '-' }, { "45.00", 'V' }, { " %)", '-' } }) ;
  Line (mlcStatistics, { { "Radiosity Depth 0 calculated:              ", '-' }, { "99", 'V' }, { " (", '-' }, { "4.00", 'V' }, { " %)", '-' } }) ;
  Line (mlcStatistics, { { "  Pass     Depth 0    Depth 1    Depth 2    Depth 3   Depth 4+           Total", '-' } }) ;
  // the size of the picture, which the front end prints after one blank, is a value as a whole
  Line (mlcStatistics, { { "Image Resolution ", '-' }, { "800 x 600", 'V' } }) ;
  Line (mlcStatistics, { { "  Image Resolution ", '-' }, { "1 x 1", 'V' } }) ;
  // but only in that very form
  Line (mlcStatistics, { { "Image Resolution 800 x", '-' } }) ;
  Line (mlcStatistics, { { "Image Resolution 800 x 600 or so", '-' } }) ;
  Line (mlcStatistics, { { "Image Resolution 800 by 600", '-' } }) ;
  Line (mlcStatistics, { { "Some Resolution 800 x 600", '-' } }) ;
  // the first thing in a line is its label, also when it is a number: the passes of the radiosity table
  Line (mlcStatistics, { { "  1           ", '-' }, { "123", 'V' }, { "          -          ", '-' }, { "45", 'V' }, { "             ", '-' }, { "168", 'V' } }) ;
  Line (mlcStatistics, { { "  5+          ", '-' }, { "7", 'V' }, { "               ", '-' }, { "7", 'V' } }) ;
  Line (mlcStatistics, { { "  Weight     ", '-' }, { "0.500", 'V' }, { "      ", '-' }, { "0.250", 'V' }, { "          - ", '-' } }) ;
  // a colon makes a value of the number after it only with a blank between them: a time of day is none
  Line (mlcStatistics, { { "Started at 12:34:56 on the day", '-' } }) ;
  Line (mlcStatistics, { { "", '-' } }) ;
}

// Times: "Parser Time" and "Render Time:".
TEST_GROUP (MessagePartsTimes)
{
  Line (mlcTimes, { { "  Parse Time:", '-' }, { "       ", 'Q' }, { "0", 'V' }, { " hours  ", 'Q' }, { "0", 'V' }, { " minutes  ", 'Q' }, { "0", 'V' },
                    { " seconds (", 'Q' }, { "0.012", 'V' }, { " seconds)", 'Q' } }) ;
  Line (mlcTimes, { { "  Trace Time:", '-' }, { "       ", 'Q' }, { "1", 'V' }, { " hours ", 'Q' }, { "12", 'V' }, { " minutes ", 'Q' }, { "34", 'V' },
                    { " seconds (", 'Q' }, { "4354.500", 'V' }, { " seconds)", 'Q' } }) ;
  Line (mlcTimes, { { "              ", '-' }, { "using ", 'Q' }, { "16", 'V' }, { " thread(s) with ", 'Q' }, { "15.678", 'V' }, { " CPU-seconds total", 'Q' } }) ;
  Line (mlcTimes, { { "              ", '-' }, { "using ", 'Q' }, { "1", 'V' }, { " thread(s)", 'Q' } }) ;
  Line (mlcTimes, { { "  Photon Time:", '-' }, { "      No photons", 'Q' } }) ;
  Line (mlcTimes, { { "  Radiosity Time:", '-' }, { "   No radiosity", 'Q' } }) ;
  // a line with no colon that is not indented is not one of these: it stays as it is
  Line (mlcTimes, { { "Something else, 12 of it", '-' } }) ;
  Line (mlcTimes, { { "", '-' } }) ;
  Line (mlcTimes, { { "    ", '-' } }) ;
}

// Lines of a render's block that are in no section: what the host says about the render.
TEST_GROUP (MessagePartsPlain)
{
  // text between single quotes is a value; an apostrophe inside it does not end it
  Line (mlcPlain, { { "Preset INI file is '", '-' }, { "C:\\Users\\O'Brien\\quickres.ini", 'V' }, { "', section is '", '-' },
                    { "[800x600, No AA]", 'V' }, { "'.", '-' } }) ;
  Line (mlcPlain, { { "Preset source file is '", '-' }, { "C:\\scenes\\test 2.pov", 'V' }, { "'.", '-' } }) ;
  Line (mlcPlain, { { "Rendering using command line '", '-' }, { "+w800 +h600 +a0.3", 'V' }, { "'.", '-' } }) ;
  Line (mlcPlain, { { "Selected render region is '", '-' }, { "10,10,100,100", 'V' }, { "'.", '-' } }) ;
  // numbers
  Line (mlcPlain, { { "Rendering with ", '-' }, { "32", 'V' }, { " threads.", '-' } }) ;
  Line (mlcPlain, { { "CPU time used: kernel ", '-' }, { "0.05", 'V' }, { " seconds, user ", '-' }, { "12.34", 'V' }, { " seconds, total ", '-' },
                    { "12.39", 'V' }, { " seconds.", '-' } }) ;
  Line (mlcPlain, { { "Elapsed time ", '-' }, { "1.23", 'V' }, { " seconds, CPU vs elapsed time ratio ", '-' }, { "10.07", 'V' }, { ".", '-' } }) ;
  Line (mlcPlain, { { "Render averaged ", '-' }, { "390243.90", 'V' }, { " PPS (", '-' }, { "25000.00", 'V' }, { " PPS CPU time) over ", '-' },
                    { "480000", 'V' }, { " pixels.", '-' } }) ;
  Line (mlcPlain, { { "an offset of ", '-' }, { "-5", 'V' }, { " and of ", '-' }, { "+3.5", 'V' }, { ", ", '-' }, { "45%", 'V' }, { " done", '-' } }) ;
  Line (mlcPlain, { { "Version ", '-' }, { "3.8.0", 'V' }, { "-beta.2", '-' } }) ;
  // nothing to colour
  Line (mlcPlain, { { "POV-Ray finished", '-' } }) ;
  Line (mlcPlain, { { "", '-' } }) ;
  // a number that is part of a word, of a file name or of a path is no value
  Line (mlcPlain, { { "Parsing 12K tokens of scene2.pov in C:\\work\\2024\\x86 with CPU-2 and a_1", '-' } }) ;
  Line (mlcPlain, { { "see render/2024/frame.png", '-' } }) ;
  // nor is one of the groups of digits of a time of day or of a date
  Line (mlcPlain, { { "Started at 12:34:56 on 2026-12-26, frame ", '-' }, { "3", 'V' }, { " at 1:02", '-' } }) ;
  Line (mlcPlain, { { "a ratio of ", '-' }, { "3", 'V' }, { ": ", '-' }, { "2", 'V' }, { " and a range of ", '-' }, { "1", 'V' }, { " - ", '-' }, { "5", 'V' } }) ;
  // an apostrophe in a word opens no quote, and a quote that is not closed is none
  Line (mlcPlain, { { "it isn't a quote, and neither is 'this", '-' } }) ;
  Line (mlcPlain, { { "it isn't here, but ", '-' }, { "7", 'V' }, { " is a number", '-' } }) ;
}

// The header line of a render's block.
TEST_GROUP (MessagePartsRenderHeader)
{
  // while the render runs
  Header ("12:34:56", "", 0, 0, 0, 0, NULL, mppPlain, { { "12:34:56", 'Q' } }) ;
  Header ("12:34:56", "scene.pov", 0, 0, 0, 0, NULL, mppPlain, { { "12:34:56", 'Q' }, { "  scene.pov", '-' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 0, 0, NULL, mppPlain, { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' } }) ;
  Header ("12:34:56", "scene.pov", 800, 0, 0, 0, NULL, mppPlain, { { "12:34:56", 'Q' }, { "  scene.pov", '-' } }) ;
  // counts are not shown while it runs
  Header ("12:34:56", "scene.pov", 800, 600, 2, 1, NULL, mppPlain, { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' } }) ;
  // ended
  Header ("12:34:56", "scene.pov", 800, 600, 0, 0, "15.20 s", mppGood,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "15.20 s", 'G' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 1, 0, "15.20 s", mppGood,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "1 warning", 'C' }, { "   ", '-' }, { "15.20 s", 'G' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 2, 0, "1:02:03", mppGood,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "2 warnings", 'C' }, { "   ", '-' }, { "1:02:03", 'G' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 0, 1, "failed", mppBad,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "1 error", 'B' }, { "   ", '-' }, { "failed", 'B' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 3, 2, "failed", mppBad,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "3 warnings", 'C' }, { ", ", '-' }, { "2 errors", 'B' },
            { "   ", '-' }, { "failed", 'B' } }) ;
  Header ("12:34:56", "scene.pov", 800, 600, 0, 0, "canceled", mppCaution,
          { { "12:34:56", 'Q' }, { "  scene.pov   ", '-' }, { "800x600", 'V' }, { "   ", '-' }, { "canceled", 'C' } }) ;
  // ended before the scene was known
  Header ("--:--:--", "", 0, 0, 0, 1, "failed", mppBad, { { "--:--:--", 'Q' }, { "   ", '-' }, { "1 error", 'B' }, { "   ", '-' }, { "failed", 'B' } }) ;
}

// Whatever the text, the runs keep to the rules: none is empty, each is a part there is, and together they are no
// longer than the text.
TEST_GROUP (MessagePartsAnyText)
{
  static const char * const texts [] =
  {
    "", " ", "  ", "....", ":", ": ", "::: ...", "(", ")", "()", "( ( )", "'", "''", "' '", "'a' 'b'", "1", "-", "-1", "1.", ".1", "1..2", "1/2/3",
    "%", "1%%", "  a....", "  a.... ", "  a....(", "  a: (b)", "  a: (b).", "  a: (b). c", "a  b  c", "    x", "  x:y", "  x: y  z: w  (r)  q....On",
    "Name....On(1)", "  Name....On  (1)  (2)", "  Name....  On", "\t\ttabs\t1", "trailing 1  ", "  12  34  56", "a (1) b (2)", "100% 'done' 3.14.15",
    "caf\xe9 12 \xe9\xe9....On", "\x80\x81\x82", "  Time: 1 2 3 (4)", "using 1", "x/1", "1/x", "(1/2)", "label 1: 2", "label: 1 2", ":1", ": 1",
  } ;
  static const MessageLineContext contexts [] = { mlcPlain, mlcOptions, mlcStatistics, mlcTimes } ;

  for (size_t c = 0 ; c < sizeof (contexts) / sizeof (contexts [0]) ; c++)
  {
    for (size_t t = 0 ; t < sizeof (texts) / sizeof (texts [0]) ; t++)
    {
      std::vector<MessagePaneRun> runs ;
      size_t                      length = strlen (texts [t]) ;
      size_t                      total = 0 ;
      int                         empty = 0 ;
      int                         unknown = 0 ;

      MessageLineRuns (contexts [c], texts [t], length, &runs) ;
      for (size_t i = 0 ; i < runs.size () ; i++)
      {
        total += runs [i].Length ;
        if (runs [i].Length == 0)
          empty++ ;
        if (runs [i].Part < mppPlain || runs [i].Part >= mppCount)
          unknown++ ;
      }
      CHECK_CONTEXT ("context %d, \"%s\": %d runs, %d of them empty, %d of no part, %d bytes of %d", (int) contexts [c], texts [t],
                     (int) runs.size (), empty, unknown, (int) total, (int) length) ;
      CHECK (empty == 0 && unknown == 0 && total <= length) ;
    }
  }
  // no text at all
  std::vector<MessagePaneRun> runs ;
  MessageLineRuns (mlcOptions, NULL, 0, &runs) ;
  CHECK (runs.empty ()) ;
}

// A line of hyphens is drawn as a rule across the pane, and its text is not shown. That must not happen to a text that somebody writes with
// #debug and that only begins, or ends, with hyphens.

TEST_GROUP (MessageRule)
{
  static const struct
  {
    const char  *Text ;
    bool        Rule ;
  } cases [] =
  {
    { "----------------------------------------------------------------------------", true },       // as the engine and the program write it
    { "---------------", true },
    { "---------------  ", true },
    { "---------------\t", true },
    { "--------------", false },
    { "", false },
    { "               ", false },
    { "--------------- x", false },
    { "---------------x", false },
    { "------------------------------ Values ------------------------------", false },
    { "x --------------------", false },
    { "-------- --------", false },
    { "===============", false },
  } ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    CHECK_CONTEXT ("'%s'", cases [i].Text) ;
    CHECK_EQ (MessageLineIsRule (cases [i].Text, strlen (cases [i].Text)), cases [i].Rule) ;
  }
  // only so many characters belong to the line
  CHECK (MessageLineIsRule ("--------------- more of the message", 15)) ;
  CHECK (!MessageLineIsRule ("----------------------------", 14)) ;
}
