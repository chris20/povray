//******************************************************************************
///
/// @file windows/pvpermittedlist.cpp
///
/// The list of the folders that scenes may write into or read from, as the page
/// Scene Permissions of the Preferences shows and changes it.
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

#include <windows.h>

#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include "pvpermitted.h"
#include "pvpermittedlist.h"
#include "pvplaces.h"

namespace povwin
{

namespace
{

bool IsSeparator (char c)
{
  return (c == '\\' || c == '/') ;
}

PermittedList::Section WithoutGaps (PermittedList::Section section)
{
  section.erase (std::remove (section.begin (), section.end (), std::string ()), section.end ()) ;
  return (section) ;
}

}

std::string PermittedMeaning (const std::string& Text, const std::vector<PermittedWord>& Words, const std::string& Start)
{
  std::string           folder = PermittedFolderOf (Text).Folder ;
  char                  full [_MAX_PATH] ;

  for (const PermittedWord& word : Words)
    if (_strnicmp (folder.c_str (), word.Word.c_str (), word.Word.size ()) == 0)
    {
      std::string place = word.Folder ;
      if (!place.empty () && IsSeparator (place.back ()))
        place.pop_back () ;
      folder = place + folder.substr (word.Word.size ()) ;
      break ;
    }
  if (folder.empty () || folder.size () >= sizeof (full) - 1)
    return (std::string ()) ;
  if (!IsSeparator (folder.back ()))
    folder += '\\' ;
  const bool            drive = folder [1] == ':' ;
  const bool            root = IsSeparator (folder [drive ? 2 : 0]) ;
  if (!root)
    folder = drive || Start.empty () ? std::string () : Start + folder ;                      // (from where "C:pics" is meant, only Windows knows)
  else if (!drive && !IsSeparator (folder [1]))
    folder = Start.size () > 2 && Start [1] == ':' ? Start.substr (0, 2) + folder : "" ;      // "\pics": on the drive of that folder
  if (folder.empty ())
    return (std::string ()) ;
  const DWORD           length = GetFullPathName (folder.c_str (), sizeof (full), full, NULL) ;
  return (length > 0 && length < sizeof (full) ? full : "") ;
}

std::string PermittedIniText (const std::string& Text)
{
  static const char     ends [] = " \t\"'" ;

  if (Text.empty () || (strchr (ends, Text.front ()) == NULL && strchr (ends, Text.back ()) == NULL))
    return (Text) ;
  return ("\"" + Text + "\"") ;
}

bool HoldsOneOf (const std::string& Folder, const std::vector<std::string>& Others)
{
  return (std::any_of (Others.begin (), Others.end (), [&Folder] (const std::string& other) { return (InsideFolder (other, Folder)) ; })) ;
}

PermittedList::PermittedList (const Section& Write, const Section& Read, const std::vector<PermittedWord>& Words, const std::string& Start)
{
  m_Before [1] = Write ;
  m_Before [0] = Read ;
  for (int write = 1 ; write >= 0 ; write--)
  {
    m_Before [write].resize (std::min (m_Before [write].size (), (size_t) PermittedMost)) ;
    for (const std::string& text : m_Before [write])
      if (!text.empty ())
        m_Entries.push_back ({ write != 0, text, PermittedMeaning (text, Words, Start), PermittedFolderOf (text).WithFolders }) ;
  }
}

int PermittedList::Find (const std::string& Folder) const
{
  for (size_t i = 0 ; i < m_Entries.size () ; i++)
    if (InsideFolder (m_Entries [i].Folder, Folder) && InsideFolder (Folder, m_Entries [i].Folder))
      return ((int) i) ;
  return (-1) ;
}

int PermittedList::Room (bool Write) const
{
  const auto            first = std::find_if (m_Entries.begin (), m_Entries.end (), [] (const PermittedEntry& entry) { return (!entry.Write) ; }) ;
  const int             writes = (int) (first - m_Entries.begin ()) ;
  const int             all = (int) m_Entries.size () ;

  return ((Write ? writes : all - writes) >= PermittedMost ? -1 : Write ? writes : all) ;
}

int PermittedList::Add (const std::string& Folder)
{
  const std::string     text = Folder.empty () ? Folder : PermittedText (PermittedFolder (Folder, false)) ;
  const int             place = text.empty () ? -1 : Room (true) ;

  if (place >= 0)
    m_Entries.insert (m_Entries.begin () + place, PermittedEntry ({ true, text, Folder, false })) ;
  return (place) ;
}

int PermittedList::Change (int Entry, bool Write, bool WithFolders)
{
  if (Entry < 0 || Entry >= (int) m_Entries.size ())
    return (-1) ;
  PermittedEntry        entry = m_Entries [Entry] ;
  const int             place = entry.Write == Write ? Entry : Room (Write) ;

  if (place < 0 || entry.Folder.empty ())
    return (-1) ;
  // (the name in front of the mark is what the entry is read as, whatever else stands there: with that name there always is a text)
  if (entry.WithFolders != WithFolders)
    entry.Text = PermittedText (PermittedFolder (PermittedFolderOf (entry.Text).Folder, WithFolders)) ;
  entry.WithFolders = WithFolders ;
  entry.Write = Write ;
  m_Entries.erase (m_Entries.begin () + Entry) ;
  const int             now = place > Entry ? place - 1 : place ;
  m_Entries.insert (m_Entries.begin () + now, entry) ;
  return (now) ;
}

void PermittedList::Remove (int Entry)
{
  if (Entry >= 0 && Entry < (int) m_Entries.size ())
    m_Entries.erase (m_Entries.begin () + Entry) ;
}

std::vector<PermittedStep> PermittedList::Steps (void) const
{
  std::vector<PermittedStep> steps ;
  Section               now [2] ;

  for (const PermittedEntry& entry : m_Entries)
    now [entry.Write].push_back (entry.Text) ;
  // An entry that goes from one section into the other is in both for a moment: the one that gets it comes first. Within a section the entries
  // only move to lower numbers, so none is written over before it has its new number.
  const int             first = now [1].size () > WithoutGaps (m_Before [1]).size () ? 1 : 0 ;
  for (int write : { first, 1 - first })
  {
    if (now [write] == WithoutGaps (m_Before [write]))
      continue ;
    for (size_t i = 0 ; i < std::max (now [write].size (), m_Before [write].size ()) ; i++)
    {
      const std::string old = i < m_Before [write].size () ? m_Before [write] [i] : "" ;
      const std::string text = i < now [write].size () ? now [write] [i] : "" ;
      if (old != text)
        steps.push_back ({ write != 0, (int) i, PermittedIniText (text) }) ;
    }
  }
  return (steps) ;
}

}
