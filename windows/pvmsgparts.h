//******************************************************************************
///
/// @file windows/pvmsgparts.h
///
/// The parts of the lines of a render's block in the message pane: which stretch
/// of a line is a value, a switch, a remark. Needs no window.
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

#ifndef POVRAY_WINDOWS_PVMSGPARTS_H
#define POVRAY_WINDOWS_PVMSGPARTS_H

#include <stddef.h>

#include <string>
#include <vector>

#include "cmedit\msgpane.h"

// The message pane can show stretches of a line in colours of their own (MessagePaneRun, cmedit\msgpane.h). This file
// says which stretches of the lines of a render's block are what: it knows the text the front end prints
// (source\frontend\renderfrontend.cpp) and what the host says about a render (pvengine.cpp). It needs no window; its
// tests are tests\windows\test_msgparts.cpp.
//
// Only what is recognised for certain is given a part. Anything else stays plain, so that text in a form this file
// does not know looks as it always did.

namespace povwin
{

// What a line is read as: by the section of the console text it stands in.
enum MessageLineContext
{
  mlcPlain,                                         // in none of the sections below
  mlcOptions,                                       // an echo of options: "  Name.....Value" and "  Name: value"
  mlcStatistics,                                    // statistics: labels, and the numbers that are their values
  mlcTimes                                          // times: "  Trace Time:  0 hours  0 minutes  1 seconds (1.234 seconds)"
} ;

// The runs of a line. Runs is emptied first; the runs it gets follow each other from the start of Text, none is
// empty, and together they are never longer than Text.
//
// A number, where the rules below speak of one, is digits with any further groups of a point and digits ("12",
// "0.300", "3.8.0"), with the sign in front of it and the percent sign after it if it has them. It is not part of a
// word or of a path: no letter, digit, underscore, point, slash or backslash stands directly before it (nor a
// hyphen that follows a word), and no letter, digit, underscore or backslash directly after it. Nor is it one of
// the groups of digits of a time of day or of a date, which a colon or a hyphen joins to the digits before or after
// it ("12:34:56", "2026-12-26").
//
// mlcOptions. A line holds items, two or more blanks apart. An item is a name, then either a row of three or more
// points (mppLeader) or a colon, then its value to the end of the item: mppOn if it is "On", mppOff if it is "Off" or
// "Disabled", else mppValue. A remark in parentheses that ends an item, a full stop after it or not, is mppQuiet and
// the numbers in it mppValue ("(Method 2, Threshold 0.300)"); a parenthesis that does not end the item, as in a path,
// is part of the value. A line with no such item that is indented by four or more blanks is a value as a whole (a
// library path).
//
// mlcStatistics. A number is mppValue where it stands as a value: after two or more blanks, after a colon and one or
// more blanks, after an opening parenthesis, or directly after the slash that follows such a number ("5/5"). The
// first thing in a line is never one (the number of a pass in a table), nor is a number that is a word of a label
// ("test 0:"). One line is known by its words: in "Image Resolution 800 x 600" the size is one value.
//
// mlcTimes. What follows the first colon is mppQuiet and the numbers in it mppValue. An indented line with no colon
// (the "using 4 thread(s) ..." line under a time) is that from its first character that is not a blank; a line with
// no colon that is not indented stays plain.
//
// mlcPlain. The text between single quotes is mppValue (a quote opens at the start of the line or after a blank or
// an opening parenthesis, and the quote that closes it is the next one followed by a blank, a full stop, a comma, a
// semicolon, a closing parenthesis or the end of the line), and so are numbers outside quotes.
void MessageLineRuns (MessageLineContext Context, const char *Text, size_t Length, std::vector<MessagePaneRun> *Runs) ;

// Whether a line of a message is a rule: the engine puts one of hyphens around its statistics, and the pane draws a line across
// instead. A text that only begins with hyphens is a text.
bool MessageLineIsRule (const char *Text, size_t Length) ;

// The header line of a render's block, and its runs: the time of day the render started (mppQuiet), two blanks and
// the scene's name, three blanks and the size of the picture as "800x600" (mppValue); and once the render has ended,
// three blanks and the counts of its warnings (mppCaution) and of its errors (mppBad), those that are not zero, with
// a comma and a blank between the two, then three blanks and how it ended (Outcome, as HowItWent: mppGood, mppCaution
// or mppBad). Outcome NULL: the render is still running. An empty Scene, or a Width or Height of 0, leaves that part
// out. Runs may be NULL; it is emptied first.
std::string MessageRenderHeader (const char *Clock, const char *Scene, unsigned Width, unsigned Height, int Warnings,
                                 int Errors, const char *Outcome, MessagePanePart HowItWent,
                                 std::vector<MessagePaneRun> *Runs) ;

}
// end of namespace povwin

#endif // POVRAY_WINDOWS_PVMSGPARTS_H
