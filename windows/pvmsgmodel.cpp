//******************************************************************************
///
/// @file windows/pvmsgmodel.cpp
///
/// What POV-Ray's messages mean for the message pane's structure. The
/// producers in pvtext.cpp hand their finished lines here, ProcessSession its
/// warnings and errors and the start of each animation frame, and the render
/// start and stop code tells it when a render begins and ends; this decides
/// the level of each line, the blocks, the sections and the items, counts
/// repeats, and passes it all to the pane (cmedit\msgpane.cpp), which knows
/// nothing of POV-Ray.
///
/// @copyright
/// @parblock
///
/// Persistence of Vision Ray Tracer ('POV-Ray') version 3.8.
/// Copyright 1991-2018 Persistence of Vision Raytracer Pty. Ltd.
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
#define _WIN32_IE COMMONCTRL_VERSION

#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <string>
#include <unordered_map>
#include <vector>

#include "pvengine.h"
#include "pvedit.h"
#include "pvmsgmodel.h"
#include "pvmsgparts.h"
#include "base/builtinfiles.h"

// this must be the last file included
#include "syspovdebug.h"

namespace povwin
{

// every kind starts open
MessageFoldDefaults     MessageFoldStates =
{
  true,
  true,
  true,
  {
    true,                                           // msParserOptions
    true,                                           // msAnimationOptions
    true,                                           // msImageOutputOptions
    true,                                           // msInformationOutputOptions
    true,                                           // msParserStatistics
    true,                                           // msParserTime
    true,                                           // msRenderOptions
    true,                                           // msRenderStatistics
    true                                            // msRenderTime
  }
} ;

bool                    MessageRememberStates = true ;

namespace
{

// The kinds of block whose open state is a setting ([Messages] Open<Key> in pvedit.ini; the Options dialog's Messages
// page shows them in this order, a group's under its title)
const char              OptionEchoes [] = "Option echoes:" ;
const char              StatisticsAndTimes [] = "Statistics and times:" ;

const MessageBlockSwitch BlockSwitches [] =
{
  { "Startup",                  "The start-up text",            NULL,               &MessageFoldStates.StartupBlock,                              true },
  { "Warning",                  "The detail of warnings",       NULL,               &MessageFoldStates.WarningItem,                               true },
  { "PossibleError",            "The detail of possible errors", NULL,              &MessageFoldStates.PossibleErrorItem,                         true },
  { "ParserOptions",            "Parser options",               OptionEchoes,       &MessageFoldStates.Sections [msParserOptions],                true },
  { "AnimationOptions",         "Animation options",            OptionEchoes,       &MessageFoldStates.Sections [msAnimationOptions],             true },
  { "ImageOutputOptions",       "Image output options",         OptionEchoes,       &MessageFoldStates.Sections [msImageOutputOptions],           true },
  { "InformationOutputOptions", "Information output options",   OptionEchoes,       &MessageFoldStates.Sections [msInformationOutputOptions],     true },
  { "RenderOptions",            "Render options",               OptionEchoes,       &MessageFoldStates.Sections [msRenderOptions],                true },
  { "ParserStatistics",         "Parser statistics",            StatisticsAndTimes, &MessageFoldStates.Sections [msParserStatistics],             true },
  { "ParserTime",               "Parser time",                  StatisticsAndTimes, &MessageFoldStates.Sections [msParserTime],                   true },
  { "RenderStatistics",         "Render statistics",            StatisticsAndTimes, &MessageFoldStates.Sections [msRenderStatistics],             true },
  { "RenderTime",               "Render time",                  StatisticsAndTimes, &MessageFoldStates.Sections [msRenderTime],                   true },
} ;

// a message longer than this is split after its first sentence (when it has one after SplitAfter characters)
const size_t            SplitLength = 160 ;
const size_t            SplitAfter = 40 ;

// a repeated warning lists at most this many of its occurrences; the rest are counted on one line under them
const int               MaxListed = 100 ;

// The sections of console text. The front end (source\frontend\renderfrontend.cpp) prints each under a title line;
// most have a rule of dashes before the title, the option echoes after the first follow each other without one. A
// title is recognised only as a whole line of the render's console text, and those that are printed after a rule
// only directly after one; the rules directly before and after a title are not shown.
struct SectionTitle
{
  const char            *Text ;
  MessageSection        Section ;
  bool                  AfterRule ;
} ;

const SectionTitle      Titles [] =
{
  { "Parser Options",                               msParserOptions,            false },
  { "Animation Options",                            msAnimationOptions,         false },
  { "Image Output Options",                         msImageOutputOptions,       false },
  { "Information Output Options",                   msInformationOutputOptions, false },
  { "Parser Statistics",                            msParserStatistics,         true },
  { "Parser Time",                                  msParserTime,               true },
  { "Render Options",                               msRenderOptions,            true },
  { "Render Statistics",                            msRenderStatistics,         true },
  { "Render Statistics (Partial Image Rendered)",   msRenderStatistics,         true },
  { "Render Time:",                                 msRenderTime,               true },
} ;

// the session's last words on a render (vfe\vfecontrol.cpp): plain lines of the render block, after any section or
// frame, each shown as what it says of the render
struct ClosingLine
{
  const char            *Text ;
  MessagePanePart       Part ;
} ;

const ClosingLine       ClosingLines [] =
{
  { "POV-Ray finished",         mppGood },
  { "Render failed",            mppBad },
  { "Render cancelled by user", mppCaution },
} ;

// a block that is open: new lines go under the innermost one
struct OpenBlock
{
  MessagePaneId         Header ;
  int                   Level ;
  MessageBlockKind      Kind ;
  int                   Tag ;                       // its header's: of a section, mbSection + its MessageSection
} ;

struct RenderState
{
  bool                  Active ;
  time_t                Start ;
  std::string           Scene ;                     // file name without its path
  unsigned              Width ;
  unsigned              Height ;
  int                   Warnings ;                  // possible errors count as warnings
  int                   Errors ;
  MessagePaneId         Header ;
} ;

// A warning or possible error shown once with a count. Its lines: the summary, the rest of the message if any, then
// the first occurrence's location; from the second occurrence on that location line is the first of a list of the
// occurrences, with the file's full path above the list while they are all in one file.
struct RepeatedItem
{
  MessagePaneId         Summary ;
  std::string           Text ;                      // the summary line without the count
  MessagePaneKind       Kind ;
  MessageItemType       Type ;
  int                   Level ;                     // of the summary line
  bool                  Header ;
  int                   Count ;
  MessagePaneId         BeforeList ;                // the summary or the last line of the rest of the message
  MessagePaneId         Location ;                  // the first occurrence's location line (0: it had no file)
  std::string           File ;                      // the first occurrence's file, full path
  int                   Line ;
  int                   Column ;
  bool                  Listing ;                   // the location line has become the list
  MessagePaneId         Path ;                      // the full path above the list (0: none)
  int                   Listed ;
  MessagePaneId         LastListed ;
  MessagePaneId         More ;                      // the "and N more" line (0: none yet)
} ;

std::vector<OpenBlock>  Blocks ;
RenderState             Render ;
MessagePaneId           PreviousRender ;            // the header of the last render block that ended
MessagePaneId           LastPlain ;                 // the last plain line added (a carriage return replaces it)
std::string             LastPlainText ;             // its text, without a count
MessagePaneKind         LastPlainKind = mpkNormal ;
int                     LastPlainLevel ;
int                     LastPlainCount ;            // how many times it was said in a row
int                     LastPlainReading = -1 ;     // how its text is read for its parts (LineReading)
MessagePanePart         LastPlainWhole = mppPlain ; // the part all of it is, if not mppPlain
MessagePaneKind         LastKind = mpkNormal ;      // of the last line added
bool                    LastWasHeader ;
bool                    Starting ;                  // the start-up block is open
bool                    ShowStartup ;               // this start the start-up block stays open whatever its setting
MessagePaneId           Startup ;                   // its header
MessagePaneKind         StartupLastKind ;           // of its last line
bool                    RenderSeen ;                // a render has started since start-up
bool                    FromSession ;               // the text comes from the render session (ProcessSession)
bool                    PendingRule ;               // a rule of the console text, not shown until the next line says
bool                    DropRule ;                  // a section title was the last line: a rule now is not shown
MessagePaneId           Frame ;                     // the header of the animation frame running, or 0
int                     FrameNumber ;               // its number
bool                    FrameHasItem ;              // it holds a warning or an error
std::unordered_map<std::string, RepeatedItem> Repeats ;   // by type and message, for the render or frame running

int ContentLevel (void)
{
  return (Blocks.empty () ? 0 : Blocks.back ().Level + 1) ;
}

MessagePaneLine Attributes (MessagePaneKind kind, int level)
{
  MessagePaneLine       a ;

  memset (&a, 0, sizeof (a)) ;
  a.Kind = kind ;
  a.Level = level ;
  return (a) ;
}

MessagePaneId Add (const MessagePaneLine &a, const std::string &text)
{
  MessagePaneId id = MessagePaneAddLine (&a, text.data (), text.size ()) ;
  LastKind = a.Kind ;
  LastWasHeader = a.Header ;
  return (id) ;
}

// consecutive dividers collapse into one, and a block does not start with one
bool SkipDivider (MessagePaneKind kind)
{
  return (kind == mpkDivider && MessagePaneLastLine () != 0 && (LastKind == mpkDivider || LastWasHeader)) ;
}

// one run: all of the text as one part
std::vector<MessagePaneRun> Whole (const std::string &text, MessagePanePart part)
{
  std::vector<MessagePaneRun> runs ;

  if (!text.empty ())
  {
    MessagePaneRun r = { text.size (), part } ;
    runs.push_back (r) ;
  }
  return (runs) ;
}

// block headers (start-up, render, section, frame) are shown strong; runs, if any, are the parts of the text
MessagePaneId OpenBlockHeader (MessageBlockKind kind, const std::string &text, bool expanded, int tag = -1,
                               const std::vector<MessagePaneRun> *runs = NULL)
{
  MessagePaneLine a = Attributes (mpkNormal, ContentLevel ()) ;
  a.Header = true ;
  a.Expanded = expanded ;
  a.Strong = true ;
  a.Tag = tag < 0 ? kind : tag ;
  if (runs != NULL && !runs->empty ())
  {
    a.Runs = runs->data () ;
    a.RunCount = runs->size () ;
  }
  OpenBlock b = { Add (a, text), a.Level, kind, a.Tag } ;
  Blocks.push_back (b) ;
  return (b.Header) ;
}

// How the text of a plain line is read for its parts (MessageLineContext, pvmsgparts.h), or -1 for a line that is
// not read at all. Only the normal lines of a render are read: in a section of the console text as that section's
// lines, anywhere else as what the host says about the render. Warnings, errors, debug output and everything
// outside a render stay as they are.
int LineReading (MessagePaneKind kind)
{
  if (!Render.Active || kind != mpkNormal)
    return (-1) ;
  if (Blocks.empty () || Blocks.back ().Kind != mbSection)
    return (mlcPlain) ;
  switch (Blocks.back ().Tag - mbSection)
  {
    case msParserOptions :
    case msAnimationOptions :
    case msImageOutputOptions :
    case msInformationOutputOptions :
    case msRenderOptions :
         return (mlcOptions) ;

    case msParserStatistics :
    case msRenderStatistics :
         return (mlcStatistics) ;

    case msParserTime :
    case msRenderTime :
         return (mlcTimes) ;
  }
  return (mlcPlain) ;
}

// The runs of a plain line as it is shown. The first Said bytes of Shown are what was said: all of it Whole if that
// is a part, else read as Reading says (LineReading). What follows them is the count of a line said more than once,
// which is quiet. A line that is not of the normal kind has no runs.
void PlainRuns (MessagePaneKind kind, int reading, MessagePanePart whole, const std::string &shown, size_t said,
                std::vector<MessagePaneRun> &runs)
{
  runs.clear () ;
  if (kind != mpkNormal)
    return ;
  if (said > shown.size ())
    said = shown.size () ;
  if (whole != mppPlain)
    runs = Whole (shown.substr (0, said), whole) ;
  else if (reading >= 0)
    MessageLineRuns ((MessageLineContext) reading, shown.data (), said, &runs) ;
  if (shown.size () > said)
  {
    size_t covered = 0 ;
    for (size_t i = 0 ; i < runs.size () ; i++)
      covered += runs [i].Length ;
    if (covered < said)
    {
      MessagePaneRun rest = { said - covered, mppPlain } ;
      runs.push_back (rest) ;
    }
    MessagePaneRun count = { shown.size () - said, mppQuiet } ;
    runs.push_back (count) ;
  }
}

// close the innermost blocks down to and including the first of this kind
void CloseBlock (MessageBlockKind kind)
{
  for (size_t i = Blocks.size () ; i-- > 0 ; )
  {
    if (Blocks [i].Kind == kind)
    {
      Blocks.resize (i) ;
      return ;
    }
  }
}

std::string WithCount (const std::string &text, int count)
{
  char        str [32] ;

  if (count < 2)
    return (text) ;
  sprintf (str, "  (x%d)", count) ;
  return (text + str) ;
}

bool IsBlank (const std::string &text)
{
  for (size_t i = 0 ; i < text.size () ; i++)
    if (text [i] != ' ' && text [i] != '\t')
      return (false) ;
  return (true) ;
}

// A plain line at the current level. One that says again what the line directly before it said (same text, kind and
// level, nothing in between) is counted on that line instead; empty lines and rules are always added. With
// closesOpenLine the line is the open line, now complete. Whole, if it is a part, is what all of the line is shown
// as; otherwise the parts of a line are read from its text (LineReading).
void AddPlain (MessagePaneKind kind, const char *text, size_t length, bool closesOpenLine, MessagePanePart whole = mppPlain)
{
  std::string                 s (text != NULL ? text : "", text != NULL ? length : 0) ;
  int                         level = ContentLevel () ;
  std::vector<MessagePaneRun> runs ;

  if (kind != mpkDivider && !IsBlank (s) && LastPlain != 0 && LastPlain == MessagePaneLastLine () &&
      kind == LastPlainKind && level == LastPlainLevel && s == LastPlainText)
  {
    if (closesOpenLine)
      MessagePaneCloseOpenLine (NULL, NULL, 0) ;
    std::string t = WithCount (s, ++LastPlainCount) ;
    PlainRuns (kind, LastPlainReading, LastPlainWhole, t, s.size (), runs) ;
    MessagePaneReplaceLine (LastPlain, kind, t.data (), t.size (), runs.data (), runs.size ()) ;
    return ;
  }
  if (SkipDivider (kind))
  {
    // nothing to add, but an open line that was just closed must still go from the screen
    if (closesOpenLine)
      MessagePaneCloseOpenLine (NULL, NULL, 0) ;
    return ;
  }
  int reading = LineReading (kind) ;
  PlainRuns (kind, reading, whole, s, s.size (), runs) ;
  MessagePaneLine a = Attributes (kind, level) ;
  a.Runs = runs.data () ;
  a.RunCount = runs.size () ;
  if (closesOpenLine)
  {
    LastPlain = MessagePaneCloseOpenLine (&a, s.data (), s.size ()) ;
    LastKind = kind ;
    LastWasHeader = false ;
  }
  else
    LastPlain = Add (a, s) ;
  LastPlainText = s ;
  LastPlainKind = kind ;
  LastPlainLevel = level ;
  LastPlainCount = 1 ;
  LastPlainReading = reading ;
  LastPlainWhole = whole ;
}

//------------------------------------------------------------------------------------------------------------------------
// sections

const SectionTitle *FindTitle (const std::string &text)
{
  for (size_t i = 0 ; i < sizeof (Titles) / sizeof (Titles [0]) ; i++)
    if (text == Titles [i].Text)
      return (&Titles [i]) ;
  return (NULL) ;
}

// what one of the session's last words on a render is shown as; mppPlain for a line that is none of them
MessagePanePart ClosingPart (const std::string &text)
{
  for (size_t i = 0 ; i < sizeof (ClosingLines) / sizeof (ClosingLines [0]) ; i++)
    if (text == ClosingLines [i].Text)
      return (ClosingLines [i].Part) ;
  return (mppPlain) ;
}

void FlushPendingRule (void)
{
  if (!PendingRule)
    return ;
  PendingRule = false ;
  AddPlain (mpkDivider, "", 0, false) ;
}

void EndSection (void)
{
  if (!Blocks.empty () && Blocks.back ().Kind == mbSection)
    Blocks.pop_back () ;
}

// a line that is not the render's console text follows: a rule held back is shown, and any section ends
void NotConsole (void)
{
  DropRule = false ;
  FlushPendingRule () ;
  EndSection () ;
}

//------------------------------------------------------------------------------------------------------------------------
// render blocks

std::string ClockTime (time_t t)
{
  char        str [16] ;
  struct tm   *tm = localtime (&t) ;

  if (tm == NULL)
    return ("--:--:--") ;
  sprintf (str, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec) ;
  return (str) ;
}

std::string Elapsed (double seconds)
{
  char        str [32] ;

  if (seconds < 0)
    seconds = 0 ;
  if (seconds < 60)
  {
    sprintf (str, "%.2f s", seconds) ;
    return (str) ;
  }
  unsigned s = (unsigned) (seconds + 0.5) ;
  if (s < 3600)
    sprintf (str, "%u:%02u", s / 60, s % 60) ;
  else
    sprintf (str, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60) ;
  return (str) ;
}

// The header line of the render's block and the parts of it (MessageRenderHeader, pvmsgparts.h). Outcome is NULL
// while the render runs; once it has ended it is how, shown as the part How.
std::string RenderHeader (const char *outcome, MessagePanePart how, std::vector<MessagePaneRun> &runs)
{
  return (MessageRenderHeader (ClockTime (Render.Start).c_str (), Render.Scene.c_str (), Render.Width, Render.Height,
                               Render.Warnings, Render.Errors, outcome, how, &runs)) ;
}

void OpenRenderBlock (void)
{
  std::vector<MessagePaneRun> runs ;
  std::string                 s = RenderHeader (NULL, mppPlain, runs) ;

  Render.Header = OpenBlockHeader (mbRender, s, true, -1, &runs) ;
  MessagePaneSetKeep (Render.Header) ;
}

//------------------------------------------------------------------------------------------------------------------------
// items

std::string BaseName (const std::string &path)
{
  size_t i = path.find_last_of ("\\/") ;
  return (i == std::string::npos ? path : path.substr (i + 1)) ;
}

std::string FullPath (const std::string &file)
{
  char        str [_MAX_PATH * 4] ;

  // the name of a file that is built into the program is complete: it is not relative to a folder
  if (pov_base::IsBuiltinFilePath (pov_base::ASCIItoUCS2String (file.c_str ())))
    return (file) ;

  DWORD       n = GetFullPathNameA (file.c_str (), sizeof (str), str, NULL) ;

  return (n > 0 && n < sizeof (str) ? std::string (str) : file) ;
}

// the message's first line, and the rest of it as detail: after the first sentence of a long first line, and any
// further lines the message has
void SplitMessage (const std::string &message, std::string &first, std::vector<std::string> &rest)
{
  size_t      start = 0 ;
  bool        firstLine = true ;

  while (start <= message.size ())
  {
    size_t end = message.find_first_of ("\r\n", start) ;
    if (end == std::string::npos)
      end = message.size () ;
    std::string line = message.substr (start, end - start) ;
    if (firstLine)
    {
      first = line ;
      firstLine = false ;
    }
    else if (!line.empty ())
      rest.push_back (line) ;
    if (end >= message.size ())
      break ;
    start = end + 1 ;
    if (message [end] == '\r' && start < message.size () && message [start] == '\n')
      start++ ;
  }
  if (first.size () > SplitLength)
  {
    for (size_t i = SplitAfter ; i + 2 < first.size () ; i++)
    {
      if (first [i] == '.' && first [i + 1] == ' ' && isupper ((unsigned char) first [i + 2]))
      {
        rest.insert (rest.begin (), first.substr (i + 2)) ;
        first.resize (i + 1) ;
        break ;
      }
    }
  }
}

// one occurrence of a repeated item, as a line of its list
std::string Occurrence (const std::string &full, int line)
{
  char        str [32] ;
  std::string s = "\"" + BaseName (full) + "\"" ;

  if (line > 0)
  {
    sprintf (str, " line %d", line) ;
    s += str ;
  }
  return (s) ;
}

bool ItemStartsOpen (MessageItemType type)
{
  return (type == miError ? true : type == miPossibleError ? MessageFoldStates.PossibleErrorItem : MessageFoldStates.WarningItem) ;
}

// Another occurrence of an item: the count on its summary line and a line for it in the list. The pane applies
// rewrites at its next write, so a flood of repeats costs one rewrite of each line per write.
void Repeat (RepeatedItem &item, const std::string &full, int line, int column)
{
  std::string           s ;
  char                  str [64] ;

  item.Count++ ;
  s = WithCount (item.Text, item.Count) ;
  MessagePaneReplaceLine (item.Summary, item.Kind, s.data (), s.size ()) ;
  MessagePaneLine a = Attributes (item.Kind, item.Level + 1) ;
  if (!item.Listing)
  {
    item.Listing = true ;
    item.LastListed = item.BeforeList ;
    if (item.Location != 0)
    {
      s = Occurrence (item.File, item.Line) ;
      MessagePaneReplaceLine (item.Location, item.Kind, s.data (), s.size ()) ;
      // the path line goes where the first occurrence does
      MessagePaneLine p = a ;
      p.File = item.File.c_str () ;
      p.FileLine = item.Line ;
      p.FileColumn = item.Column ;
      item.Path = MessagePaneInsertLine (item.BeforeList, &p, item.File.data (), item.File.size ()) ;
      item.LastListed = item.Location ;
      item.Listed = 1 ;
    }
  }
  if (!full.empty ())
  {
    // the path above the list holds only while every occurrence is in that file
    if (item.Path != 0 && _stricmp (full.c_str (), item.File.c_str ()) != 0)
    {
      MessagePaneDeleteLine (item.Path) ;
      item.Path = 0 ;
    }
    if (item.Listed < MaxListed)
    {
      if (!item.Header)
      {
        MessagePaneSetHeader (item.Summary, true, ItemStartsOpen (item.Type)) ;
        item.Header = true ;
      }
      a.File = full.c_str () ;
      a.FileLine = line ;
      a.FileColumn = column ;
      s = Occurrence (full, line) ;
      MessagePaneId id = MessagePaneInsertLine (item.LastListed, &a, s.data (), s.size ()) ;
      if (id != 0)
      {
        item.LastListed = id ;
        item.Listed++ ;
      }
      return ;
    }
  }
  if (item.Listed < MaxListed)
    return ;
  sprintf (str, "and %d more", item.Count - item.Listed) ;
  if (item.More != 0 && MessagePaneExists (item.More))
    MessagePaneReplaceLine (item.More, item.Kind, str, strlen (str)) ;
  else
    item.More = MessagePaneInsertLine (item.LastListed, &a, str, strlen (str)) ;
}

void GoToReference (const MessagePaneReference &ref)
{
  EditGotoFilePosition (ref.File.c_str (), ref.Line, ref.Column) ;
}

// the user opened or closed a block in the fold margin: with "remember" on, new blocks of the kind start that way from
// now on, in this session and the next ones
void UserFold (MessagePaneId, int tag, bool expanded)
{
  if (!MessageRememberStates)
    return ;
  switch (tag)
  {
    case mbStartup :
         MessageFoldStates.StartupBlock = expanded ;
         break ;

    case mbWarningItem :
         MessageFoldStates.WarningItem = expanded ;
         break ;

    case mbPossibleErrorItem :
         MessageFoldStates.PossibleErrorItem = expanded ;
         break ;

    default :
         if (tag < mbSection || tag >= mbSection + msCount)
           return ;
         MessageFoldStates.Sections [tag - mbSection] = expanded ;
         break ;
  }
  EditSaveMessageBlocks () ;
}

// the settings changed (the Options dialog, the editor's colour scheme or font, pvedit.ini saved): apply them
void ApplySettings (void)
{
  update_message_pane_style () ;
  msgmodel_set_max_lines (EditGetMessageMaxLines ()) ;
}

bool Key (UINT vk)
{
  return (EditMessagePaneKey (vk)) ;
}

}

//------------------------------------------------------------------------------------------------------------------------

const char *msgmodel_section_title (MessageSection section)
{
  for (size_t i = 0 ; i < sizeof (Titles) / sizeof (Titles [0]) ; i++)
    if (Titles [i].Section == section)
      return (Titles [i].Text) ;
  return ("") ;
}

void msgmodel_initialise (void)
{
  static MessageHost    host ;
  MessagePaneHandlers   h ;

  h.GoTo = GoToReference ;
  h.UserFold = UserFold ;
  h.Key = Key ;
  MessagePaneSetHandlers (&h) ;
  host.Blocks = BlockSwitches ;
  host.BlockCount = sizeof (BlockSwitches) / sizeof (BlockSwitches [0]) ;
  host.Remember = &MessageRememberStates ;
  host.Apply = ApplySettings ;
  EditSetMessageHost (&host) ;                      // the blocks' states and "remember" from pvedit.ini
}

void msgmodel_line (MessagePaneKind kind, const char *text, size_t length)
{
  // The session prints its own banner (version, credits, libraries) when it starts, which is after the host's start-up
  // code has finished: until the first render, what the session says goes at the end of the start-up block.
  if (FromSession && !Starting && !RenderSeen && !Render.Active && Startup != 0 && MessagePaneExists (Startup))
  {
    if (kind == mpkDivider && StartupLastKind == mpkDivider)
      return ;
    MessagePaneLine a = Attributes (kind, 1) ;
    MessagePaneInsertLine (MessagePaneLastInBlock (Startup), &a, text, length) ;
    StartupLastKind = kind ;
    return ;
  }

  // the render's console text: rules and section titles
  bool console = FromSession && Render.Active && (kind == mpkNormal || kind == mpkDivider) ;
  if (console && kind == mpkDivider)
  {
    if (DropRule)
    {
      DropRule = false ;
      return ;
    }
    // held back until the next line shows whether a title follows; rules in a row are shown as one anyway
    PendingRule = true ;
    return ;
  }
  DropRule = false ;
  MessagePanePart whole = mppPlain ;
  if (console)
  {
    std::string s (text != NULL ? text : "", text != NULL ? length : 0) ;
    const SectionTitle *title = FindTitle (s) ;
    if (title != NULL && (PendingRule || !title->AfterRule))
    {
      PendingRule = false ;
      EndSection () ;
      std::vector<MessagePaneRun> runs = Whole (s, mppTitle) ;
      OpenBlockHeader (mbSection, s, MessageFoldStates.Sections [title->Section], mbSection + title->Section, &runs) ;
      DropRule = true ;
      return ;
    }
    FlushPendingRule () ;
    whole = ClosingPart (s) ;
    if (whole != mppPlain)
    {
      EndSection () ;
      CloseBlock (mbFrame) ;
    }
  }
  else
    NotConsole () ;
  AddPlain (kind, text, length, false, whole) ;
  if (Starting)
    StartupLastKind = kind ;
}

void msgmodel_from_session (bool on)
{
  FromSession = on ;
}

void msgmodel_open_line (MessagePaneKind kind, const char *text, size_t length)
{
  NotConsole () ;
  MessagePaneSetOpenLine (kind, text, length, ContentLevel ()) ;
}

void msgmodel_close_open_line (MessagePaneKind kind, const char *text, size_t length)
{
  NotConsole () ;
  AddPlain (kind, text, length, true) ;
}

// for a carriage return: the text replaces the last line, if that is a plain line, in place
void msgmodel_replace_last_line (MessagePaneKind kind, const char *text, size_t length)
{
  NotConsole () ;
  MessagePaneCloseOpenLine (NULL, NULL, 0) ;
  if (LastPlain == 0 || LastPlain != MessagePaneLastLine ())
  {
    AddPlain (kind, text, length, false) ;
    return ;
  }
  std::string                 s (text != NULL ? text : "", text != NULL ? length : 0) ;
  std::vector<MessagePaneRun> runs ;
  int                         reading = LineReading (kind) ;

  PlainRuns (kind, reading, mppPlain, s, s.size (), runs) ;
  MessagePaneReplaceLine (LastPlain, kind, s.data (), s.size (), runs.data (), runs.size ()) ;
  LastKind = kind ;
  LastPlainKind = kind ;
  LastPlainText = s ;
  LastPlainCount = 1 ;
  LastPlainReading = reading ;
  LastPlainWhole = mppPlain ;
}

void msgmodel_item (MessageItemType type, const std::string& message, const std::string& file, int line, int column)
{
  std::string               first ;
  std::string               summary ;
  std::string               full ;
  std::string               key ;
  std::vector<std::string>  detail ;
  char                      str [64] ;

  NotConsole () ;
  if (Render.Active)
  {
    if (type == miError)
      Render.Errors++ ;
    else
      Render.Warnings++ ;
    if (Frame != 0)
      FrameHasItem = true ;
  }
  if (!file.empty ())
    full = FullPath (file) ;

  // a warning or possible error said before in this render (in this frame, for an animation) is counted on its first
  // item, wherever that is; an item that is gone, or that the next trim of history removes, is not there any more
  if (type != miError && Render.Active)
  {
    key.assign (1, (char) ('0' + type)) ;
    key += message ;
    std::unordered_map<std::string, RepeatedItem>::iterator it = Repeats.find (key) ;
    if (it != Repeats.end ())
    {
      if (MessagePaneExists (it->second.Summary))
      {
        Repeat (it->second, full, line, column) ;
        return ;
      }
      // trimmed or cleared away: it starts again
      Repeats.erase (it) ;
    }
  }

  SplitMessage (message, first, detail) ;
  size_t rest = detail.size () ;
  if (!full.empty ())
  {
    summary = "\"" + BaseName (full) + "\"" ;
    if (line > 0)
    {
      sprintf (str, " line %d", line) ;
      summary += str ;
    }
    summary += ": " ;
    std::string location = full ;
    if (line > 0)
    {
      sprintf (str, ", line %d", line) ;
      location += str ;
    }
    if (column > 0)
    {
      sprintf (str, ", column %d", column) ;
      location += str ;
    }
    detail.push_back (location) ;
  }
  summary += first ;

  MessagePaneKind kind = type == miError ? mpkError : mpkWarning ;
  MessagePaneLine a = Attributes (kind, ContentLevel ()) ;
  if (!full.empty ())
  {
    a.File = full.c_str () ;
    a.FileLine = line ;
    a.FileColumn = column ;
  }
  a.Header = !detail.empty () ;
  a.Expanded = ItemStartsOpen (type) ;
  a.Strong = true ;                                 // the summary, with or without detail under it
  a.Tag = type == miError ? mbErrorItem : type == miPossibleError ? mbPossibleErrorItem : mbWarningItem ;
  MessagePaneId id = Add (a, summary) ;
  MessagePaneId beforeList = id ;
  MessagePaneId location = 0 ;
  int level = a.Level ;
  bool header = a.Header ;
  a.Header = false ;
  a.Strong = false ;
  a.Level++ ;
  a.Tag = 0 ;
  for (size_t i = 0 ; i < detail.size () ; i++)
  {
    MessagePaneId d = Add (a, detail [i]) ;
    if (i < rest)
      beforeList = d ;
    else
      location = d ;
  }
  LastPlain = 0 ;

  if (!key.empty ())
  {
    RepeatedItem &r = Repeats [key] ;
    r.Summary = id ;
    r.Text = summary ;
    r.Kind = kind ;
    r.Type = type ;
    r.Level = level ;
    r.Header = header ;
    r.Count = 1 ;
    r.BeforeList = beforeList ;
    r.Location = location ;
    r.File = full ;
    r.Line = line ;
    r.Column = column ;
    r.Listing = false ;
    r.Path = 0 ;
    r.Listed = 0 ;
    r.LastListed = 0 ;
    r.More = 0 ;
  }
}

void msgmodel_startup_begin (void)
{
  Blocks.clear () ;
  Starting = true ;
  RenderSeen = false ;
  StartupLastKind = mpkNormal ;
  // the time of day is quiet, as it is in the header of a render
  std::string clock = ClockTime (time (NULL)) ;
  std::vector<MessagePaneRun> runs = Whole (clock, mppQuiet) ;
  Startup = OpenBlockHeader (mbStartup, clock + "  POV-Ray for Windows started", true, -1, &runs) ;
}

// The first start after an installation or an upgrade shows the start-up text (the credits and the notices of the
// libraries) open, whatever the setting of the start-up block says; the setting is left as it is for later starts.
void msgmodel_show_startup (void)
{
  ShowStartup = true ;
}

void msgmodel_startup_end (void)
{
  if (!Starting)
    return ;
  Starting = false ;
  for (size_t i = 0 ; i < Blocks.size () ; i++)
    if (Blocks [i].Kind == mbStartup)
      MessagePaneSetExpanded (Blocks [i].Header, MessageFoldStates.StartupBlock || ShowStartup) ;
  CloseBlock (mbStartup) ;
}

void msgmodel_render_begin (void)
{
  msgmodel_startup_end () ;
  NotConsole () ;
  RenderSeen = true ;
  if (Render.Active)
    msgmodel_render_end (roFailed, 0) ;
  // the previous render collapses to its header, whatever the user did to it
  if (PreviousRender != 0)
    MessagePaneSetExpanded (PreviousRender, false) ;
  Blocks.clear () ;
  Repeats.clear () ;
  Frame = 0 ;
  FrameHasItem = false ;
  Render.Active = true ;
  Render.Start = time (NULL) ;
  Render.Scene.clear () ;
  Render.Width = Render.Height = 0 ;
  Render.Warnings = Render.Errors = 0 ;
  OpenRenderBlock () ;
}

void msgmodel_render_scene (const char *fileName, unsigned width, unsigned height)
{
  if (!Render.Active)
    return ;
  Render.Scene = fileName != NULL ? BaseName (fileName) : "" ;
  Render.Width = width ;
  Render.Height = height ;
  std::vector<MessagePaneRun> runs ;
  std::string s = RenderHeader (NULL, mppPlain, runs) ;
  MessagePaneReplaceLine (Render.Header, mpkNormal, s.data (), s.size (), runs.data (), runs.size ()) ;
}

// Each frame of an animation is a block of the render's. The frame before closes unless it holds a warning or an
// error; repeats are counted within a frame.
void msgmodel_render_frame (int frame, int totalFrames)
{
  char        str [64] ;

  // the session can announce a frame more than once (the first, around its pre-scene shell-out)
  if (!Render.Active || (Frame != 0 && frame == FrameNumber && MessagePaneExists (Frame)))
    return ;
  NotConsole () ;
  CloseBlock (mbFrame) ;
  if (Frame != 0 && !FrameHasItem)
    MessagePaneSetExpanded (Frame, false) ;
  Repeats.clear () ;
  sprintf (str, "Frame %d of %d", frame, totalFrames) ;
  std::vector<MessagePaneRun> runs = Whole (str, mppTitle) ;
  Frame = OpenBlockHeader (mbFrame, str, true, -1, &runs) ;
  FrameNumber = frame ;
  FrameHasItem = false ;
}

void msgmodel_render_end (RenderOutcome outcome, double seconds)
{
  if (!Render.Active)
    return ;
  NotConsole () ;
  Render.Active = false ;
  std::string result = outcome == roCompleted ? Elapsed (seconds) : outcome == roCancelled ? "canceled" : "failed" ;
  std::vector<MessagePaneRun> runs ;
  std::string s = RenderHeader (result.c_str (), outcome == roCompleted ? mppGood : outcome == roCancelled ? mppCaution : mppBad, runs) ;
  MessagePaneReplaceLine (Render.Header, mpkNormal, s.data (), s.size (), runs.data (), runs.size ()) ;
  CloseBlock (mbRender) ;
  PreviousRender = Render.Header ;
  Render.Header = 0 ;
  Repeats.clear () ;
  Frame = 0 ;
  // the pane keeps protecting this block from trimming until the next render's takes over: its last lines are still
  // to be written, and a block over the cap would otherwise go whole
}

void msgmodel_clear (void)
{
  MessagePaneClear () ;
  Blocks.clear () ;
  Repeats.clear () ;
  Starting = false ;
  Startup = 0 ;
  PreviousRender = 0 ;
  LastPlain = 0 ;
  LastKind = mpkNormal ;
  LastWasHeader = false ;
  PendingRule = false ;
  DropRule = false ;
  Frame = 0 ;
  Render.Header = 0 ;
}

void msgmodel_resume (void)
{
  if (Render.Active && Render.Header == 0)
    OpenRenderBlock () ;
}

void msgmodel_set_max_lines (int lines)
{
  MessagePaneSetMaxLines (lines > 0 ? (size_t) lines : 0) ;
}

}
