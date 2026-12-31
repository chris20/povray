//******************************************************************************
///
/// @file windows/pvmsgparts.cpp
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

#include "pvmsgparts.h"

#include <string.h>

namespace povwin
{

namespace
{

const size_t            NoPosition = (size_t) -1 ;

bool IsBlank (char c)
{
  return (c == ' ' || c == '\t') ;
}

bool IsDigit (char c)
{
  return (c >= '0' && c <= '9') ;
}

// a character of a word: a letter, a digit, an underscore, or a byte that is not ASCII
bool IsWord (char c)
{
  return (IsDigit (c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || (unsigned char) c >= 0x80) ;
}

// The runs of one line as they are found, from left to right: To says what the text is from where the call before it
// ended. Stretches of one part that follow each other become one run, and none is empty.
class Collector
{
public:
  Collector (std::vector<MessagePaneRun> *runs, size_t length) : Runs (runs), Length (length), At (0)
  {
  }

  void To (size_t end, MessagePanePart part)
  {
    if (end > Length)
      end = Length ;
    if (end <= At)
      return ;
    if (!Runs->empty () && Runs->back ().Part == part)
      Runs->back ().Length += end - At ;
    else
    {
      MessagePaneRun r = { end - At, part } ;
      Runs->push_back (r) ;
    }
    At = end ;
  }

  // a plain run at the end says nothing
  void Finish (void)
  {
    if (!Runs->empty () && Runs->back ().Part == mppPlain)
      Runs->pop_back () ;
  }

private:
  std::vector<MessagePaneRun> *Runs ;
  size_t                      Length ;
  size_t                      At ;
} ;

// The row of digits that begins at s [first], with any further groups of a point and digits: where it ends.
size_t DigitsEnd (const char *s, size_t n, size_t first)
{
  size_t end = first ;

  while (end < n && IsDigit (s [end]))
    end++ ;
  while (end + 1 < n && s [end] == '.' && IsDigit (s [end + 1]))
  {
    end++ ;
    while (end < n && IsDigit (s [end]))
      end++ ;
  }
  return (end) ;
}

// Whether the digits s [first, end) are a number by what stands around them (pvmsgparts.h): if so, Start is where the
// number begins (at its sign, if it has one) and End where it ends (after its percent sign, if it has one). With
// AfterSlash a slash directly before the digits does not count against them.
bool IsNumber (const char *s, size_t n, size_t first, size_t *start, size_t *end, bool afterSlash = false)
{
  *start = first ;
  if (first > 0)
  {
    char before = s [first - 1] ;
    if (before == '+' || before == '-')
    {
      // a sign, unless it is a hyphen after a word ("CPU-2") or after a point
      if (first >= 2 && (IsWord (s [first - 2]) || s [first - 2] == '.'))
        return (false) ;
      *start = first - 1 ;
    }
    else if (IsWord (before) || before == '.' || before == '\\' || (before == '/' && !afterSlash))
      return (false) ;
    else if (before == ':' && first >= 2 && IsDigit (s [first - 2]))
      return (false) ;                              // the minutes or the seconds of a time of day
  }
  if (*end < n && (IsWord (s [*end]) || s [*end] == '\\'))
    return (false) ;
  // a group of a time of day or of a date that others follow
  if (*end + 1 < n && (s [*end] == ':' || s [*end] == '-') && IsDigit (s [*end + 1]))
    return (false) ;
  if (*end < n && s [*end] == '%')
    (*end)++ ;
  return (true) ;
}

// the numbers in s [from, to) are values, and everything else of it is Rest
void Numbers (Collector &c, const char *s, size_t n, size_t from, size_t to, MessagePanePart rest)
{
  for (size_t i = from ; i < to ; )
  {
    if (!IsDigit (s [i]))
    {
      i++ ;
      continue ;
    }
    size_t start ;
    size_t end = DigitsEnd (s, to, i) ;
    size_t next = end ;
    if (IsNumber (s, n, i, &start, &end) && start >= from && end <= to)
    {
      c.To (start, rest) ;
      c.To (end, mppValue) ;
      next = end ;
    }
    i = next ;
  }
  c.To (to, rest) ;
}

// If a remark in parentheses begins at s [i] and ends its item: where it ends (after its closing parenthesis); else 0.
// It ends its item when the end of the line follows it, or blanks to the end of the line, or two or more blanks, or a
// full stop that is itself followed by a blank or the end of the line.
size_t RemarkEnd (const char *s, size_t n, size_t i)
{
  size_t      close = i ;
  int         depth = 0 ;

  if (i >= n || s [i] != '(')
    return (0) ;
  for ( ; close < n ; close++)
  {
    if (s [close] == '(')
      depth++ ;
    else if (s [close] == ')' && --depth == 0)
      break ;
  }
  if (close >= n)
    return (0) ;
  size_t after = close + 1 ;
  if (after < n && s [after] == '.' && (after + 1 == n || IsBlank (s [after + 1])))
    return (after) ;
  size_t blanks = after ;
  while (blanks < n && IsBlank (s [blanks]))
    blanks++ ;
  return (blanks == n || blanks - after >= 2 ? after : 0) ;
}

// an echo of options
void OptionRuns (Collector &c, const char *s, size_t n)
{
  size_t      i = 0 ;
  bool        any = false ;

  while (i < n && IsBlank (s [i]))
    i++ ;
  size_t indent = i ;
  while (i < n)
  {
    size_t remark = RemarkEnd (s, n, i) ;
    if (remark != 0)
    {
      c.To (i, mppPlain) ;
      Numbers (c, s, n, i, remark, mppQuiet) ;
      i = remark ;
      any = true ;
    }
    else
    {
      // the name: up to a row of points or a colon; a gap of two blanks before either means this is no item
      size_t separator = NoPosition ;
      bool   points = false ;
      size_t j = i ;
      for ( ; j < n ; j++)
      {
        if (IsBlank (s [j]) && j + 1 < n && IsBlank (s [j + 1]))
          break ;
        if (s [j] == ':' && (j + 1 == n || IsBlank (s [j + 1])))
        {
          separator = j ;
          break ;
        }
        if (s [j] == '.' && j > i && s [j - 1] != '.' && j + 2 < n && s [j + 1] == '.' && s [j + 2] == '.')
        {
          separator = j ;
          points = true ;
          break ;
        }
      }
      if (separator == NoPosition)
        i = j ;
      else
      {
        size_t value = separator + 1 ;
        any = true ;
        if (points)
        {
          while (value < n && s [value] == '.')
            value++ ;
          c.To (separator, mppPlain) ;
          c.To (value, mppLeader) ;
        }
        while (value < n && IsBlank (s [value]))
          value++ ;
        // the value: to a gap of two blanks, to a remark that ends the item, or to the end of the line
        size_t end = value ;
        while (end < n)
        {
          if (!IsBlank (s [end]))
          {
            end++ ;
            continue ;
          }
          size_t blanks = end ;
          while (blanks < n && IsBlank (s [blanks]))
            blanks++ ;
          if (blanks == n || blanks - end >= 2 || RemarkEnd (s, n, blanks) != 0)
            break ;
          end = blanks ;
        }
        if (end > value)
        {
          size_t          length = end - value ;
          MessagePanePart part = mppValue ;

          if (length == 2 && memcmp (s + value, "On", 2) == 0)
            part = mppOn ;
          else if ((length == 3 && memcmp (s + value, "Off", 3) == 0) || (length == 8 && memcmp (s + value, "Disabled", 8) == 0))
            part = mppOff ;
          c.To (value, mppPlain) ;
          c.To (end, part) ;
        }
        i = end ;
      }
    }
    while (i < n && IsBlank (s [i]))
      i++ ;
  }
  if (!any && indent >= 4 && indent < n)
  {
    // a library path, without the blanks that may follow it
    size_t end = n ;
    while (end > indent && IsBlank (s [end - 1]))
      end-- ;
    c.To (indent, mppPlain) ;
    c.To (end, mppValue) ;
  }
}

// "Image Resolution 800 x 600", the one line of the statistics whose value follows its label after a single blank:
// whether the line is that, and where the size begins and ends
bool ImageResolution (const char *s, size_t n, size_t *from, size_t *to)
{
  static const char label [] = "Image Resolution " ;
  const size_t      length = sizeof (label) - 1 ;
  size_t            i = 0 ;

  while (i < n && IsBlank (s [i]))
    i++ ;
  if (n - i <= length || memcmp (s + i, label, length) != 0)
    return (false) ;
  i += length ;
  *from = i ;
  while (i < n && IsDigit (s [i]))
    i++ ;
  if (i == *from || n - i < 4 || memcmp (s + i, " x ", 3) != 0)
    return (false) ;
  i += 3 ;
  size_t height = i ;
  while (i < n && IsDigit (s [i]))
    i++ ;
  *to = i ;
  while (i < n && IsBlank (s [i]))
    i++ ;
  return (*to > height && i == n) ;
}

// statistics: the numbers that stand as values
void StatisticsRuns (Collector &c, const char *s, size_t n)
{
  size_t      i = 0 ;
  size_t      lastValueEnd = NoPosition ;
  size_t      from ;
  size_t      to ;

  if (ImageResolution (s, n, &from, &to))
  {
    c.To (from, mppPlain) ;
    c.To (to, mppValue) ;
    return ;
  }

  // the first thing in the line is its label, whatever it is
  while (i < n && IsBlank (s [i]))
    i++ ;
  while (i < n && !IsBlank (s [i]))
    i++ ;
  while (i < n)
  {
    if (!IsDigit (s [i]))
    {
      i++ ;
      continue ;
    }
    size_t start ;
    size_t end = DigitsEnd (s, n, i) ;
    size_t next = end ;
    bool   afterSlash = i > 0 && s [i - 1] == '/' && lastValueEnd == i - 1 ;
    if (IsNumber (s, n, i, &start, &end, afterSlash))
    {
      // what stands before it: blanks, and before those a colon or an opening parenthesis. A colon with no blank after
      // it is no label's: "12:34:56".
      size_t blanks = 0 ;
      while (start > blanks && IsBlank (s [start - 1 - blanks]))
        blanks++ ;
      char before = start > blanks ? s [start - 1 - blanks] : '\0' ;
      if (afterSlash || blanks >= 2 || (before == ':' && blanks >= 1) || before == '(')
      {
        c.To (start, mppPlain) ;
        c.To (end, mppValue) ;
        lastValueEnd = end ;
        next = end ;
      }
    }
    i = next ;
  }
}

// times: what follows the colon, or all of an indented line that has none
void TimeRuns (Collector &c, const char *s, size_t n)
{
  size_t      from = 0 ;

  while (from < n && s [from] != ':')
    from++ ;
  if (from < n)
    from++ ;
  else
  {
    from = 0 ;
    while (from < n && IsBlank (s [from]))
      from++ ;
    if (from == 0)
      return ;
  }
  c.To (from, mppPlain) ;
  Numbers (c, s, n, from, n, mppQuiet) ;
}

// a line in no section: text between single quotes, and numbers
void PlainRuns (Collector &c, const char *s, size_t n)
{
  size_t      from = 0 ;

  for (size_t i = 0 ; i < n ; i++)
  {
    if (s [i] != '\'' || (i > 0 && !IsBlank (s [i - 1]) && s [i - 1] != '('))
      continue ;
    size_t close = NoPosition ;
    for (size_t j = i + 1 ; j < n && close == NoPosition ; j++)
      if (s [j] == '\'' && (j + 1 == n || IsBlank (s [j + 1]) || s [j + 1] == '.' || s [j + 1] == ',' || s [j + 1] == ';' || s [j + 1] == ')'))
        close = j ;
    if (close == NoPosition)
      continue ;
    Numbers (c, s, n, from, i + 1, mppPlain) ;
    c.To (close, mppValue) ;
    from = close ;
    i = close ;
  }
  Numbers (c, s, n, from, n, mppPlain) ;
}

std::string Counted (int count, const char *what)
{
  return (std::to_string (count) + " " + what + (count == 1 ? "" : "s")) ;
}

}
// end of the anonymous namespace

void MessageLineRuns (MessageLineContext context, const char *text, size_t length, std::vector<MessagePaneRun> *runs)
{
  if (runs == NULL)
    return ;
  runs->clear () ;
  if (text == NULL || length == 0)
    return ;
  Collector c (runs, length) ;
  switch (context)
  {
    case mlcOptions :
         OptionRuns (c, text, length) ;
         break ;

    case mlcStatistics :
         StatisticsRuns (c, text, length) ;
         break ;

    case mlcTimes :
         TimeRuns (c, text, length) ;
         break ;

    default :
         PlainRuns (c, text, length) ;
         break ;
  }
  c.Finish () ;
}

bool MessageLineIsRule (const char *text, size_t length)
{
  while (length > 0 && IsBlank (text [length - 1]))
    length-- ;
  for (size_t i = 0 ; i < length ; i++)
    if (text [i] != '-')
      return (false) ;
  return (length >= 15) ;
}

std::string MessageRenderHeader (const char *clock, const char *scene, unsigned width, unsigned height, int warnings,
                                 int errors, const char *outcome, MessagePanePart howItWent,
                                 std::vector<MessagePaneRun> *runs)
{
  std::vector<MessagePaneRun> own ;
  std::string                 s = clock != NULL ? clock : "" ;

  if (runs == NULL)
    runs = &own ;
  runs->clear () ;
  // the collector takes any length: the text grows as the runs are said
  Collector c (runs, NoPosition) ;
  c.To (s.size (), mppQuiet) ;
  if (scene != NULL && scene [0] != '\0')
  {
    s += "  " ;
    s += scene ;
  }
  if (width > 0 && height > 0)
  {
    s += "   " ;
    c.To (s.size (), mppPlain) ;
    s += std::to_string (width) + "x" + std::to_string (height) ;
    c.To (s.size (), mppValue) ;
  }
  if (outcome != NULL)
  {
    if (warnings > 0)
    {
      s += "   " ;
      c.To (s.size (), mppPlain) ;
      s += Counted (warnings, "warning") ;
      c.To (s.size (), mppCaution) ;
    }
    if (errors > 0)
    {
      s += warnings > 0 ? ", " : "   " ;
      c.To (s.size (), mppPlain) ;
      s += Counted (errors, "error") ;
      c.To (s.size (), mppBad) ;
    }
    s += "   " ;
    c.To (s.size (), mppPlain) ;
    s += outcome ;
    c.To (s.size (), howItWent > mppPlain && howItWent < mppCount ? howItWent : mppPlain) ;
  }
  c.To (s.size (), mppPlain) ;
  c.Finish () ;
  return (s) ;
}

}
// end of namespace povwin
