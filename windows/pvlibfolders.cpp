//******************************************************************************
///
/// @file windows/pvlibfolders.cpp
///
/// The folders that an INI file names for include files, pictures and fonts, and changes to the lines that name them.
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

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <exception>
#include <fstream>
#include <iterator>

#include "base/configbase.h"
#include "base/stringutilities.h"
#include "base/textstream.h"
#include "frontend/processrenderoptions.h"
#include "povms/povmscpp.h"
#include "povms/povmsid.h"

#include "pvlibfolders.h"

// this must be the last file included
#include "base/povdebug.h"

namespace povwin
{

namespace
{

const char              FolderOption [] = "Library_Path" ;
const int               MaxFiles = 100 ;                // that a file includes; more: they include each other

bool IsSpace (char c)
{
  return (c == ' ' || c == '\t') ;
}

bool IsQuote (char c)
{
  return (c == '"' || c == '\'') ;
}

bool IsSeparator (char c)
{
  return (c == '\\' || c == '/') ;
}

// a folder that a name in the text is found from without the current one
bool IsWhole (const std::string& Name)
{
  return ((!Name.empty () && IsSeparator (Name [0])) || (Name.size () > 1 && Name [1] == ':')) ;
}

// POV-Ray's parser for INI files. It notes which line names which folder, and what the file sets besides.
class FolderReader : public pov_frontend::ProcessRenderOptions
{
  public:
    struct Found
    {
      int               Line ;
      std::string       Other ;                         // the file it stands in, if that is not the one that is read
      std::string       Folder ;
    } ;

    FolderReader (void) : m_ErrorLine (0), m_Stream (nullptr), m_LineOfOther (0), m_FileCount (0)
    {
      RecordOptions (&m_Records) ;
      m_Valid = POVMSObject_New (&m_Object, kPOVObjectClass_RenderOptions) == pov_base::kNoErr ;
    }

    ~FolderReader (void)
    {
      if (m_Valid)
        (void) POVMSObject_Delete (&m_Object) ;
    }

    void Read (const std::string& Content)
    {
      m_Content = Content ;
      if (!m_Valid)
        return ;
      try
      {
        if (ParseSettingsFile ("povray.ini", &m_Object) != pov_base::kNoErr && !m_Messages.empty ())
        {
          // the last message only says that it does not go on; the reason is the one before it
          const Message& last = m_Messages.back () ;
          m_ErrorLine = last.Line ;
          m_Error = m_Messages.size () > 1 && m_Messages [m_Messages.size () - 2].Line == last.Line ? m_Messages [m_Messages.size () - 2].Text : last.Text ;
        }
      }
      catch (const std::exception& e)
      {
        // (a file that is there and cannot be opened)
        m_ErrorLine = std::max (m_LineOfOther, 1) ;
        m_Error = e.what () ;
      }
      m_Stream = nullptr ;
    }

    const std::vector<Found>& Folders (void) const { return (m_Folders) ; }
    int ErrorLine (void) const { return (m_ErrorLine) ; }
    const std::string& Error (void) const { return (m_Error) ; }

    std::vector<std::string> OtherSettings (void) const
    {
      std::vector<std::string> settings ;

      for (const OptionRecord& record : m_Records)
        if (record.keyword != FolderOption)
          settings.push_back (record.keyword + "=" + record.value) ;
      return (settings) ;
    }

  protected:
    virtual int ReadSpecialOptionHandler (INI_Parser_Table *option, char *param, POVMSObjectPtr obj)
    {
      return (Follow (obj, [&] { return (ProcessRenderOptions::ReadSpecialOptionHandler (option, param, obj)) ; })) ;
    }

    virtual int ReadSpecialSwitchHandler (Cmd_Parser_Table *option, char *param, POVMSObjectPtr obj, bool on)
    {
      return (Follow (obj, [&] { return (ProcessRenderOptions::ReadSpecialSwitchHandler (option, param, obj, on)) ; })) ;
    }

    virtual int ProcessUnknownString (char *text, POVMSObjectPtr obj)
    {
      return (Follow (obj, [&] { return (ProcessRenderOptions::ProcessUnknownString (text, obj)) ; })) ;
    }

    virtual pov_base::ITextStream *OpenSettingsFile (const char *)
    {
      m_Stream = InMemory (m_Content) ;
      return (m_Stream) ;
    }

    virtual pov_base::ITextStream *OpenFileForRead (const char *filename, POVMSObjectPtr obj)
    {
      static const std::string nothing ;

      m_LineOfOther = m_Stream != nullptr ? (int) m_Stream->line () : 0 ;
      if (++m_FileCount > MaxFiles)
        return (nullptr) ;
      pov_base::ITextStream *stream = ProcessRenderOptions::OpenFileForRead (filename, obj) ;
      // (a name without its folder is looked for beside the scene, which nobody knows here)
      if (stream == nullptr && !IsWhole (filename))
        stream = InMemory (nothing) ;
      if (stream != nullptr)
        m_Open.push_back (filename) ;
      return (stream) ;
    }

    virtual void ParseError (const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (format, marker) ;
      va_end (marker) ;
    }

    virtual void ParseErrorAt (pov_base::ITextStream *, const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (format, marker) ;
      va_end (marker) ;
    }

    // (what does not keep the file from being used is said by a render)
    virtual void ParseWarning (const char *, ...) { }
    virtual void ParseWarningAt (pov_base::ITextStream *, const char *, ...) { }

  private:
    struct Message
    {
      int               Line ;
      std::string       Text ;
    } ;

    static pov_base::ITextStream *InMemory (const std::string& Content)
    {
      pov_base::ITextStream::FilePos start ;

      start.offset = 0 ;
      start.lineno = 1 ;
      return (new pov_base::IMemTextStream (pov_base::ASCIItoUCS2String ("povray.ini").c_str (), (const unsigned char *) Content.data (),
                                            Content.size (), start)) ;
    }

    // A file that is opened while a setting is read has come to its end with it. When the list of folders is longer afterwards,
    // the new ones stand where the parser is.
    template<class Setting> int Follow (POVMSObjectPtr obj, Setting setting)
    {
      const size_t          open = m_Open.size () ;
      const int             err = setting () ;

      m_Open.resize (open) ;
      // (each setting is made once more in an object of its own, for the records)
      if (obj == &m_Object)
        NoteFolders () ;
      return (err) ;
    }

    void NoteFolders (void)
    {
      POVMSAttributeList    list ;
      POVMSAttribute        item ;
      int                   count = 0 ;

      if (POVMSObject_Exist (&m_Object, kPOVAttrib_LibraryPath) != pov_base::kNoErr ||
          POVMSObject_Get (&m_Object, &list, kPOVAttrib_LibraryPath) != pov_base::kNoErr)
        return ;
      if (POVMSAttrList_Count (&list, &count) == pov_base::kNoErr)
        for (int i = (int) m_Folders.size () + 1 ; i <= count ; i++)
        {
          Found             found ;
          pov_base::UTF8String name ;
          found.Line = m_Stream != nullptr ? (int) m_Stream->line () : 0 ;
          found.Other = m_Open.empty () ? std::string () : m_Open.back () ;
          if (POVMSAttrList_GetNth (&list, i, &item) == pov_base::kNoErr)
          {
            (void) POVMSAttr_GetUTF8String (&item, kPOVMSType_UCS2String, name) ;
            (void) POVMSAttr_Delete (&item) ;
          }
          // (as the file system gets it: a byte for each character)
          found.Folder = pov_base::UCS2toASCIIString (pov_base::UTF8toUCS2String (name)) ;
          m_Folders.push_back (found) ;
        }
      (void) POVMSAttrList_Delete (&list) ;
    }

    void Note (const char *format, va_list marker)
    {
      char                  text [2048] ;
      Message               message ;

      _vsnprintf (text, sizeof (text) - 1, format, marker) ;
      text [sizeof (text) - 1] = '\0' ;
      message.Line = m_Stream != nullptr ? (int) m_Stream->line () : 0 ;
      message.Text = text ;
      message.Text.erase (std::min (message.Text.find ('\n'), message.Text.size ())) ;
      m_Messages.push_back (message) ;
    }

    bool                m_Valid ;
    std::string         m_Content ;
    std::vector<Found>  m_Folders ;
    int                 m_ErrorLine ;
    std::string         m_Error ;
    std::vector<Message> m_Messages ;
    pov_base::ITextStream *m_Stream ;                   // the file itself, as long as it is read
    std::vector<std::string> m_Open ;                   // the files that are open now, each included by the one before it
    int                 m_LineOfOther ;                 // where the last one was included
    int                 m_FileCount ;
    OptionRecords       m_Records ;
    POVMSObject         m_Object ;
} ;

std::string Trimmed (const std::string& Text)
{
  size_t                start = 0 ;
  size_t                end = Text.size () ;

  while (start < end && IsSpace (Text [start]))
    start++ ;
  while (end > start && IsSpace (Text [end - 1]))
    end-- ;
  return (Text.substr (start, end - start)) ;
}

// The value in a line `Library_Path = value`; the line itself if it is none. Found: it is one.
std::string ValueOf (const std::string& Line, bool& Found)
{
  const std::string     line = Trimmed (Line) ;
  const size_t          length = sizeof (FolderOption) - 1 ;
  size_t                at = length ;

  Found = false ;
  if (_strnicmp (line.c_str (), FolderOption, length) != 0)
    return (line) ;
  while (at < line.size () && IsSpace (line [at]))
    at++ ;
  if (at >= line.size () || line [at] != '=')
    return (line) ;
  Found = true ;
  return (Trimmed (line.substr (at + 1))) ;
}

// a line that would name a folder if POV-Ray could read it
bool IsFolderLine (const std::string& Line)
{
  const std::string     line = Trimmed (Line) ;
  bool                  found ;

  (void) ValueOf (Line, found) ;
  return (found || (line.size () > 1 && strchr ("+-/", line [0]) != NULL && toupper ((unsigned char) line [1]) == 'L')) ;
}

// What a line says about folders, as it stands there, without the remark at its end. One name in quotation marks comes without them.
std::string TextOf (const std::string& Line)
{
  bool                  found ;
  std::string           text = ValueOf (Line, found) ;
  char                  quote = '\0' ;

  for (size_t i = 0 ; i < text.size () ; i++)
  {
    if (quote != '\0' ? text [i] == quote : IsQuote (text [i]))
      quote = quote != '\0' ? '\0' : text [i] ;
    else if (quote == '\0' && (text [i] == ';' || text [i] == '#'))
    {
      text.erase (i) ;
      break ;
    }
  }
  text = Trimmed (text) ;
  if (text.size () > 1 && IsQuote (text [0]) && text.find (text [0], 1) == text.size () - 1)
    text = text.substr (1, text.size () - 2) ;
  return (text) ;
}

// without the separator at its end, if the name says the same without it
std::string WithoutSeparator (const std::string& Folder)
{
  std::string           folder = Folder ;

  while (folder.size () > 1 && IsSeparator (folder [folder.size () - 1]) && folder [folder.size () - 2] != ':')
    folder.erase (folder.size () - 1) ;
  return (folder) ;
}

bool SameFolder (const std::string& a, const std::string& b)
{
  std::string           x = WithoutSeparator (a) ;
  std::string           y = WithoutSeparator (b) ;

  std::replace (x.begin (), x.end (), '/', '\\') ;
  std::replace (y.begin (), y.end (), '/', '\\') ;
  return (_stricmp (x.c_str (), y.c_str ()) == 0) ;
}

bool SameEntry (const LibraryEntry& a, const LibraryEntry& b)
{
  return (a.Text == b.Text && a.Folders == b.Folders && a.State == b.State && a.Other == b.Other && a.Error == b.Error) ;
}

// Do two files set the same besides the folders? Where one of them is not read to its end, the other may have more.
bool SameSettings (const std::vector<std::string>& a, const std::vector<std::string>& b, bool Complete)
{
  const size_t          both = std::min (a.size (), b.size ()) ;

  return ((!Complete || a.size () == b.size ()) && std::equal (a.begin (), a.begin () + both, b.begin ())) ;
}

// one entry of an INI file for a line, which has these folders
LibraryEntry EntryOf (int Number, const std::string& Line, const std::vector<std::string>& Folders)
{
  LibraryEntry          entry ;

  entry.Line = Number ;
  entry.Text = TextOf (Line) ;
  entry.Folders = Folders ;
  entry.State = lsMixed ;
  return (entry) ;
}

// The entries for what was found in the lines from First on. Lines: all of them.
template<class TextLine> void AddEntries (const std::vector<FolderReader::Found>& Folders, const std::vector<TextLine>& Lines, int First,
                                          std::vector<LibraryEntry>& Entries)
{
  for (size_t i = 0 ; i < Folders.size () ; )
  {
    const FolderReader::Found &found = Folders [i] ;
    const int           last = First + found.Line - 1 ;
    const int           breaks = (int) std::count (found.Folder.begin (), found.Folder.end (), '\n') ;
    const int           number = std::max (1, last - breaks) ;
    const std::string   line = number <= (int) Lines.size () ? Lines [number - 1].Text : std::string () ;
    std::vector<std::string> folders (1, found.Folder) ;

    i++ ;
    LibraryEntry        entry ;
    if (!found.Other.empty ())
    {
      entry = EntryOf (number, found.Folder, folders) ;
      entry.Text = found.Folder ;
      entry.State = lsOtherFile ;
      entry.Other = found.Other ;
    }
    else if (breaks > 0)
    {
      entry = EntryOf (number, line, folders) ;
      entry.Text = found.Folder.substr (0, found.Folder.find ('\n')) + " ..." ;
      entry.State = lsOpenQuote ;
    }
    else
    {
      while (i < Folders.size () && Folders [i].Line == found.Line && Folders [i].Other.empty () && Folders [i].Folder.find ('\n') == std::string::npos)
        folders.push_back (Folders [i++].Folder) ;
      entry = EntryOf (number, line, folders) ;
      // does the line say all this, and nothing else, by itself?
      FolderReader      alone ;
      alone.Read (line) ;
      std::vector<std::string> its ;
      for (const FolderReader::Found &f : alone.Folders ())
        its.push_back (f.Other + f.Folder) ;
      if (its == folders)
      {
        entry.State = alone.OtherSettings ().empty () ? lsPlain : lsMixed ;
        entry.Error = alone.Error () ;
      }
    }
    Entries.push_back (entry) ;
  }
}

bool ReadContent (const std::string& Name, std::string& Content)
{
  std::ifstream         file (Name.c_str (), std::ios::binary) ;

  if (!file)
    return (false) ;
  Content.assign (std::istreambuf_iterator<char> (file), std::istreambuf_iterator<char> ()) ;
  return (true) ;
}

}

std::vector<std::string> LibraryFolders (const std::string& IniFile)
{
  std::vector<std::string> folders ;
  std::string           content ;
  FolderReader          reader ;

  if (!ReadContent (IniFile, content))
    return (folders) ;
  reader.Read (content) ;
  for (const FolderReader::Found &found : reader.Folders ())
    folders.push_back (found.Folder) ;
  return (folders) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the lines

LibraryList::LibraryList (const std::string& Content) : m_Content (Content), m_ErrorLine (0)
{
  const std::vector<TextLine> lines = LinesOf (Content) ;
  FolderReader          reader ;
  std::string           text ;

  // (with one kind of line end POV-Ray's numbers are always those of the lines here)
  for (const TextLine &line : lines)
    text += line.End.empty () ? line.Text : line.Text + "\n" ;
  reader.Read (text) ;
  m_ErrorLine = reader.ErrorLine () ;
  m_Error = reader.Error () ;
  m_Settings = reader.OtherSettings () ;

  std::vector<FolderReader::Found> found = reader.Folders () ;
  if (m_ErrorLine > 0)
    found.erase (std::remove_if (found.begin (), found.end (), [this] (const FolderReader::Found &f) { return (f.Line >= m_ErrorLine) ; }), found.end ()) ;
  AddEntries (found, lines, 1, m_Entries) ;

  // from the line on where POV-Ray stops each line is read by itself, up to the first section
  for (int number = m_ErrorLine ; number > 0 && number <= (int) lines.size () ; number++)
  {
    const std::string   &line = lines [number - 1].Text ;
    FolderReader        alone ;
    if (Trimmed (line).substr (0, 1) == "[")
      break ;
    alone.Read (line) ;
    if (alone.Folders ().empty () && !alone.Error ().empty () && IsFolderLine (line))
    {
      LibraryEntry      entry = EntryOf (number, line, std::vector<std::string> ()) ;
      entry.State = lsPlain ;
      entry.Error = alone.Error () ;
      m_Entries.push_back (entry) ;
    }
    else
      AddEntries (alone.Folders (), lines, number, m_Entries) ;
  }
}

// POV-Ray takes each of the four ways to end a line, also side by side in one file.
std::vector<LibraryList::TextLine> LibraryList::LinesOf (const std::string& Content)
{
  std::vector<TextLine> lines ;

  for (size_t at = 0 ; at < Content.size () ; )
  {
    const size_t        end = std::min (Content.find_first_of ("\r\n", at), Content.size ()) ;
    size_t              next = std::min (end + 1, Content.size ()) ;
    if (next < Content.size () && (Content [next] == '\r' || Content [next] == '\n') && Content [next] != Content [end])
      next++ ;
    TextLine            line = { Content.substr (at, end - at), Content.substr (end, next - end) } ;
    lines.push_back (line) ;
    at = next ;
  }
  return (lines) ;
}

int LibraryList::Find (const std::string& Folder) const
{
  for (size_t i = 0 ; i < m_Entries.size () ; i++)
    for (const std::string &folder : m_Entries [i].Folders)
      if (SameFolder (folder, Folder))
        return ((int) i) ;
  return (-1) ;
}

// The change is made if these are the entries of the new text, and if everything else in it says what it said before.
bool LibraryList::Take (const std::vector<TextLine>& Lines, const std::vector<LibraryEntry>& Entries)
{
  std::string           content ;

  for (const TextLine &line : Lines)
    content += line.Text + line.End ;
  LibraryList           changed (content) ;
  if (changed.m_Entries.size () != Entries.size () || !std::equal (Entries.begin (), Entries.end (), changed.m_Entries.begin (), SameEntry))
    return (false) ;
  if (!SameSettings (m_Settings, changed.m_Settings, m_ErrorLine == 0 && changed.m_ErrorLine == 0))
    return (false) ;
  *this = changed ;
  return (true) ;
}

// Behind the last line that names folders. If there is none, at the end of what every render reads: in front of the first section, and
// of the remarks that belong to it.
size_t LibraryList::PlaceForNew (const std::vector<TextLine>& Lines) const
{
  size_t                section = 0 ;

  if (!m_Entries.empty ())
    return (std::min ((size_t) m_Entries.back ().Line, Lines.size ())) ;
  while (section < Lines.size () && Trimmed (Lines [section].Text).substr (0, 1) != "[")
    section++ ;
  if (section == Lines.size ())
    return (section) ;
  size_t                place = section ;
  while (place > 0 && Trimmed (Lines [place - 1].Text).find_first_of (";#") == 0)
    place-- ;
  return (place > 0 ? place : section) ;
}

bool LibraryList::Add (const std::string& Folder)
{
  const std::vector<TextLine> lines = LinesOf (m_Content) ;
  const std::string     end = !lines.empty () && !lines [0].End.empty () ? lines [0].End : std::string ("\r\n") ;
  const size_t          place = PlaceForNew (lines) ;
  const std::string     name = WithoutSeparator (Folder) ;
  std::string           asUTF8 ;
  FolderReader          reader ;

  if (name.empty ())
    return (false) ;
  // POV-Ray reads as UTF-8 what can be read that way. The few names in the code page that look like it have to be written so, with
  // two bytes for each byte beyond ASCII.
  for (size_t i = 0 ; i < name.size () ; i++)
  {
    const unsigned char c = (unsigned char) name [i] ;
    if (c < 0x80)
      asUTF8 += name [i] ;
    else
    {
      asUTF8 += (char) (0xC0 | (c >> 6)) ;
      asUTF8 += (char) (0x80 | (c & 0x3F)) ;
    }
  }
  const std::string     forms [] = { name, asUTF8 } ;
  for (int i = 0 ; i < 2 ; i++)
  {
    std::vector<TextLine> changed = lines ;
    std::vector<LibraryEntry> entries = m_Entries ;
    TextLine            line = { std::string (FolderOption) + "=\"" + reader.EscapeFileName (forms [i]) + "\"", end } ;
    if (place > 0 && changed [place - 1].End.empty ())
      changed [place - 1].End = end ;
    changed.insert (changed.begin () + place, line) ;
    entries.push_back (EntryOf ((int) place + 1, line.Text, std::vector<std::string> (1, name))) ;
    entries.back ().State = lsPlain ;
    if (Take (changed, entries))
      return (true) ;
  }
  return (false) ;
}

bool LibraryList::Remove (int Entry)
{
  std::vector<TextLine> lines = LinesOf (m_Content) ;
  std::vector<LibraryEntry> entries = m_Entries ;

  if (Entry < 0 || Entry >= (int) m_Entries.size () || m_Entries [Entry].State != lsPlain)
    return (false) ;
  lines.erase (lines.begin () + (m_Entries [Entry].Line - 1)) ;
  entries.erase (entries.begin () + Entry) ;
  return (Take (lines, entries)) ;
}

int LibraryList::PlaceAfter (int Entry, int Step) const
{
  const int             count = (int) m_Entries.size () ;
  int                   place = Entry + Step ;

  if (Entry < 0 || Entry >= count || place < 0 || place >= count || m_Entries [Entry].State != lsPlain)
    return (-1) ;
  // what comes from one line is passed together
  while (place + Step >= 0 && place + Step < count && m_Entries [place + Step].Line == m_Entries [place].Line)
    place += Step ;
  return (place) ;
}

// The ends of the lines stay in their places, so nothing has to be known about the last line.
bool LibraryList::Move (int Entry, int Step)
{
  const int             place = PlaceAfter (Entry, Step) ;
  std::vector<TextLine> lines = LinesOf (m_Content) ;
  std::vector<LibraryEntry> entries = m_Entries ;

  if (place < 0)
    return (false) ;
  const int             from = m_Entries [Entry].Line - 1 ;
  const int             to = m_Entries [place].Line - 1 ;
  if (m_Entries [place].State == lsPlain)
    std::swap (lines [from].Text, lines [to].Text) ;
  else                                                  // that line stays: this one goes to its other side
    for (int i = from ; i != to ; i += Step)
      std::swap (lines [i].Text, lines [i + Step].Text) ;
  entries.erase (entries.begin () + Entry) ;
  entries.insert (entries.begin () + place, m_Entries [Entry]) ;
  return (Take (lines, entries)) ;
}

}
