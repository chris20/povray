//******************************************************************************
///
/// @file windows/pvsizes.cpp
///
/// The entries of the menu Size and Quality, worked out from the sections of the file
/// with the sizes (quickres.ini). No window, so that the tests can use it.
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

#include "pvsizes.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace povwin
{

// ---- reading the file ------------------------------------------------------------------------------------------------
//
// The rules are those of ProcessOptions::Parse_INI_File (source/frontend/processoptions.cpp): options before the first section
// hold for all of them, sections with one name are one, an option ends its line, and several switches can stand in a line.

static std::string Lower (std::string Text)
{
  for (char& c : Text)
    c = (char) tolower ((unsigned char) c) ;
  return (Text) ;
}

// the text up to one of these characters, which is the place to go on from
static std::string Until (const char *&s, const char *Ends)
{
  const char *start = s ;

  s += strcspn (s, Ends) ;
  return (std::string (start, s)) ;
}

static std::string Value (const char *&s)
{
  if (*s != '"' && *s != '\'')
    return (Until (s, " \t,;#\"'")) ;

  const char  quote [] = { *s++, '\0' } ;
  std::string value = Until (s, quote) ;
  if (*s != '\0')
    s++ ;
  return (value) ;
}

// (the program takes the beginning of a word for the word)
static bool IsOn (const std::string& Value)
{
  const std::string value = Lower (Value) ;

  for (const char *word : { "on", "true", "yes", "1" })
    if (strncmp (word, value.c_str (), std::min (strlen (word), value.size ())) == 0)
      return (true) ;
  return (false) ;
}

static void SetOption (SizeSection& Section, const std::string& Option, const std::string& Value)
{
  if (Option == "width")
    Section.Width = atoi (Value.c_str ()) ;
  else if (Option == "height")
    Section.Height = atoi (Value.c_str ()) ;
  else if (Option == "antialias")
    Section.Smooth = IsOn (Value) ;
  else if (Option == "jitter")
    Section.Antialiasing [Option] = IsOn (Value) ;
  else if (Option == "antialias_threshold" || Option == "antialias_depth" || Option == "antialias_confidence" || Option == "antialias_gamma" ||
           Option == "sampling_method" || Option == "jitter_amount")
    Section.Antialiasing [Option] = atof (Value.c_str ()) ;
  else
    Section.Other = true ;
}

// a switch of the command line, without its sign: "W800", "A0.3"
static void SetSwitch (SizeSection& Section, bool On, const std::string& Switch)
{
  static const struct { const char *Letters ; const char *Option ; } switches [] =
  {
    { "w", "width" }, { "h", "height" }, { "a", "antialias_threshold" }, { "ac", "antialias_confidence" }, { "ag", "antialias_gamma" },
    { "am", "sampling_method" }, { "j", "jitter_amount" }, { "r", "antialias_depth" }
  } ;
  size_t      n = 0 ;

  while (n < Switch.size () && isalpha ((unsigned char) Switch [n]))
    n++ ;
  const std::string letters = Lower (Switch.substr (0, n)) ;
  if (letters == "a")
    Section.Smooth = On ;
  if (letters == "j")
    Section.Antialiasing ["jitter"] = On ;
  for (const auto& s : switches)
  {
    if (letters == s.Letters)
    {
      if (n < Switch.size ())
        SetOption (Section, s.Option, Switch.substr (n)) ;
      return ;
    }
  }
  Section.Other = true ;
}

std::vector<SizeSection> ReadSizes (const std::string& Ini)
{
  static const char         ends [] = " \t,;#\"'[]=" ;
  std::vector<SizeSection>  sections ;
  SizeSection               all ;               // what stands before the first section
  int                       now = -1 ;

  for (const char *text = Ini.c_str () ; *(text += strspn (text, "\r\n")) != '\0' ; )
  {
    const std::string line = Until (text, "\r\n") ;
    for (const char *s = line.c_str () ; *(s += strspn (s, " \t")) != '\0' && *s != ';' && *s != '#' ; )
    {
      if (*s == '[')
      {
        const char  *end = strchr (s, ']') ;
        if (end == NULL)
          break ;
        const std::string name (s, end + 1) ;
        s = end + 1 ;
        for (now = 0 ; now < (int) sections.size () && Lower (sections [now].Name) != Lower (name) ; now++) ;
        if (now == (int) sections.size ())
        {
          sections.push_back (all) ;
          sections [now].Name = name ;
          sections [now].Other = false ;
        }
        continue ;
      }

      SizeSection& section = now < 0 ? all : sections [now] ;
      if (*s == '+' || *s == '-' || *s == '/')
      {
        const bool  on = *s++ != '-' ;
        std::string word = Until (s, ends) ;
        if (*s == '"' || *s == '\'')
          word += Value (s) ;
        SetSwitch (section, on, word) ;
        continue ;
      }

      const std::string option = Lower (Until (s, ends)) ;
      s += strspn (s, " \t") ;
      if (option.empty () || *s != '=')
        section.Other = true ;                  // the name of another INI file, for one
      else
      {
        s++ ;
        s += strspn (s, " \t") ;
        SetOption (section, option, Value (s)) ;
      }
      break ;
    }
  }
  return (sections) ;
}

// ---- the entries -----------------------------------------------------------------------------------------------------

// they give the same picture, and take the same time
static bool AreSame (const SizeSection& a, const SizeSection& b)
{
  return (!a.Other && !b.Other && a.Width == b.Width && a.Height == b.Height && a.Smooth == b.Smooth && (!a.Smooth || a.Antialiasing == b.Antialiasing)) ;
}

// a section's name as a menu shows it: without its brackets, and an "&" is not an access key
static std::string NameInMenu (const std::string& Name)
{
  std::string text ;

  for (size_t i = 1 ; i + 1 < Name.size () ; i++)
    text += Name [i] == '&' ? "&&" : std::string (1, Name [i]) ;
  return (text) ;
}

std::vector<SizeEntry> SizeEntries (const std::vector<SizeSection>& Sections)
{
  struct Size
  {
    SizeEntry   Entry ;
    int         Width ;
    int         Height ;
  } ;
  std::vector<Size>         sizes ;
  std::vector<SizeEntry>    others ;
  std::vector<SizeEntry>    entries ;

  for (int i = 0 ; i < (int) Sections.size () ; i++)
  {
    const SizeSection& s = Sections [i] ;
    if (!s.Other && s.Width > 0 && s.Height > 0)
    {
      auto      size = std::find_if (sizes.begin (), sizes.end (), [&] (const Size& x) { return (x.Width == s.Width && x.Height == s.Height) ; }) ;
      if (size == sizes.end ())
      {
        Size    x = { { std::to_string (s.Width) + " x " + std::to_string (s.Height), -1, -1 }, s.Width, s.Height } ;
        size = sizes.insert (sizes.end (), x) ;
      }
      int&      place = s.Smooth ? size->Entry.Smooth : size->Entry.Plain ;
      if (place < 0)
        place = i ;
      if (AreSame (Sections [place], s))
        continue ;
    }
    SizeEntry   own = { NameInMenu (s.Name), s.Smooth ? -1 : i, s.Smooth ? i : -1 } ;
    others.push_back (own) ;
  }

  std::stable_sort (sizes.begin (), sizes.end (), [] (const Size& a, const Size& b)
  {
    const long long x = (long long) a.Width * a.Height ;
    const long long y = (long long) b.Width * b.Height ;
    return (x != y ? x < y : a.Width < b.Width) ;
  }) ;
  for (const Size& size : sizes)
    entries.push_back (size.Entry) ;
  entries.insert (entries.end (), others.begin (), others.end ()) ;
  return (entries) ;
}

void LimitEntries (std::vector<SizeEntry>& Entries, int Most, int Keep)
{
  if ((int) Entries.size () <= Most)
    return ;
  if (Keep >= Most)
    Entries [Most - 1] = Entries [Keep] ;
  Entries.resize (Most) ;
}

int EntryOfSection (const std::vector<SizeEntry>& Entries, const std::vector<SizeSection>& Sections, int Section)
{
  if (Section < 0)
    return (-1) ;
  for (int i = 0 ; i < (int) Entries.size () ; i++)
    for (int s : { Entries [i].Plain, Entries [i].Smooth })
      if (s == Section || (s >= 0 && AreSame (Sections [s], Sections [Section])))
        return (i) ;
  return (-1) ;
}

int SectionOfEntry (const SizeEntry& Entry, bool Smooth)
{
  const int   wanted = Smooth ? Entry.Smooth : Entry.Plain ;

  return (wanted >= 0 ? wanted : Smooth ? Entry.Plain : Entry.Smooth) ;
}

}
