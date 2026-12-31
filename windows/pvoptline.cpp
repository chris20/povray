//******************************************************************************
///
/// @file windows/pvoptline.cpp
///
/// The line of options for a render, word by word, and the fields of the window Picture Settings (see pvoptline.h).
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
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <algorithm>

#include "base/configbase.h"
#include "base/textstream.h"
#include "frontend/processrenderoptions.h"
#include "povms/povmscpp.h"
#include "povms/povmsid.h"

#include "pvoptline.h"

// this must be the last file included
#include "base/povdebug.h"

namespace povwin
{

namespace
{

// POV-Ray's parser for options. It writes nothing anywhere: it tells what was set, and the first thing it could not read.
class OptionReader : public pov_frontend::ProcessRenderOptions
{
  public:
    explicit OptionReader (bool ReadFiles) : m_ReadFiles (ReadFiles), m_NamesFile (false)
    {
      RecordOptions (&m_Records) ;
      m_Valid = POVMSObject_New (&m_Object, kPOVObjectClass_RenderOptions) == pov_base::kNoErr ;
    }

    ~OptionReader (void)
    {
      if (m_Valid)
        (void) POVMSObject_Delete (&m_Object) ;
    }

    void ReadFile (const std::string& Name)
    {
      if (m_Valid)
        (void) ParseFile (Name.c_str (), &m_Object) ;
    }

    void ReadLine (const std::string& Line)
    {
      if (m_Valid)
        (void) ParseString (Line.c_str (), &m_Object) ;
    }

    RenderSettings Settings (void)
    {
      RenderSettings        settings ;
      int                   length = 0 ;

      for (size_t i = 0 ; i < m_Records.size () ; i++)
      {
        std::string value = m_Records [i].value ;
        if (value.size () >= 2 && value [0] == '"' && value [value.size () - 1] == '"')
          value = value.substr (1, value.size () - 2) ;
        settings [m_Records [i].keyword] = value ;
      }

      // The records are meant for an INI file, where a $ or % in a name may have to be written twice. The option itself has the name.
      const RenderSettings::iterator picture = settings.find ("Output_File_Name") ;
      if (picture != settings.end () && POVMSUtil_GetUCS2StringLength (&m_Object, kPOVAttrib_OutputFile, &length) == pov_base::kNoErr && length > 0)
      {
        std::vector<POVMSUCS2> name (length) ;
        if (POVMSUtil_GetUCS2String (&m_Object, kPOVAttrib_OutputFile, name.data (), &length) == pov_base::kNoErr)
          picture->second = pov_base::UCS2toASCIIString (name.data ()) ;
      }
      return (settings) ;
    }

    bool NamesFile (void) const { return (m_NamesFile) ; }

    // The first line of the first message, not longer than a window can show. What stops POV-Ray comes before what it only remarks.
    std::string Error (void) const
    {
      const std::string&    message = m_Error.empty () ? m_Remark : m_Error ;
      std::string           text = message.substr (0, message.find ('\n')) ;

      if (text.size () > 100)
        text = text.substr (0, 97) + "..." ;
      return (text) ;
    }

  protected:
    virtual void ParseError (const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (m_Error, format, marker) ;
      va_end (marker) ;
    }

    virtual void ParseErrorAt (pov_base::ITextStream *, const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (m_Error, format, marker) ;
      va_end (marker) ;
    }

    virtual void ParseWarning (const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (m_Remark, format, marker) ;
      va_end (marker) ;
    }

    virtual void ParseWarningAt (pov_base::ITextStream *, const char *format, ...)
    {
      va_list               marker ;

      va_start (marker, format) ;
      Note (m_Remark, format, marker) ;
      va_end (marker) ;
    }

    virtual pov_base::ITextStream *OpenFileForRead (const char *filename, POVMSObjectPtr obj)
    {
      m_NamesFile = true ;
      return (m_ReadFiles ? ProcessRenderOptions::OpenFileForRead (filename, obj) : nullptr) ;
    }

  private:
    static void Note (std::string& Message, const char *format, va_list marker)
    {
      char                  text [512] ;

      if (!Message.empty ())
        return ;
      _vsnprintf (text, sizeof (text) - 1, format, marker) ;
      text [sizeof (text) - 1] = '\0' ;
      Message = text ;
    }

    bool                m_ReadFiles ;
    bool                m_NamesFile ;
    bool                m_Valid ;
    std::string         m_Error ;                       // the first one of each kind
    std::string         m_Remark ;
    OptionRecords       m_Records ;
    POVMSObject         m_Object ;
} ;

bool IsQuote (char c)
{
  return (c == '"' || c == '\'') ;
}

bool IsSpace (char c)
{
  return (isspace ((unsigned char) c) != 0) ;
}

// where a word without quotes ends: at a space or one of the characters that POV-Ray does not take into it
size_t EndOfPlain (const std::string& Text, size_t At, const char *AlsoAt)
{
  while (At < Text.size () && !IsSpace (Text [At]) && !IsQuote (Text [At]) && Text [At] != ';' && Text [At] != '#' &&
         strchr (AlsoAt, Text [At]) == NULL)
    At++ ;
  return (At) ;
}

// where a word in quotes ends: behind the closing one. At: the opening one.
size_t EndOfQuoted (const std::string& Text, size_t At)
{
  size_t                end = Text.find (Text [At], At + 1) ;

  return (end == std::string::npos ? Text.size () : end + 1) ;
}

bool SetsOneOf (const RenderSettings& Settings, const std::vector<std::string>& Names)
{
  for (size_t i = 0 ; i < Names.size () ; i++)
    if (Settings.find (Names [i]) != Settings.end ())
      return (true) ;
  return (false) ;
}

void AppendWord (std::string& Text, const std::string& Word)
{
  if (!Text.empty () && !IsSpace (Text [Text.size () - 1]))
    Text += ' ' ;
  Text += Word ;
}

bool IsFile (const std::string& Name)
{
  struct _stat64        info ;                      // (stat () fails for a file of 2 GB or more)

  return (!Name.empty () && _stat64 (Name.c_str (), &info) == 0 && (info.st_mode & S_IFREG) != 0) ;
}

void TrimRight (std::string& Text)
{
  while (!Text.empty () && IsSpace (Text [Text.size () - 1]))
    Text.erase (Text.size () - 1) ;
}

}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the line

std::vector<OptionLine::Piece> OptionLine::Split (void) const
{
  std::vector<Piece>    pieces ;
  size_t                at = 0 ;

  for ( ; ; )
  {
    while (at < m_Text.size () && IsSpace (m_Text [at]))
      at++ ;
    if (at >= m_Text.size ())
      return (pieces) ;

    Piece piece = { at, 0 } ;
    const char first = m_Text [at] ;
    if (IsQuote (first))
      at = EndOfQuoted (m_Text, at) ;
    else if (first == '+' || first == '-' || first == '/')
    {
      at = EndOfPlain (m_Text, at + 1, "[]=") ;
      if (at < m_Text.size () && IsQuote (m_Text [at]))
        at = EndOfQuoted (m_Text, at) ;
    }
    else
    {
      const size_t name = EndOfPlain (m_Text, at, "[]=") ;
      if (name > at && name < m_Text.size () && m_Text [name] == '=')
      {
        at = name + 1 ;
        at = at < m_Text.size () && IsQuote (m_Text [at]) ? EndOfQuoted (m_Text, at) : EndOfPlain (m_Text, at, "") ;
      }
      else
        at = EndOfPlain (m_Text, at, "") ;
    }
    if (at == piece.Start)
      at++ ;                                    // a character with which nothing can begin
    piece.Length = at - piece.Start ;
    pieces.push_back (piece) ;
  }
}

std::vector<std::string> OptionLine::Words (void) const
{
  const std::vector<Piece> pieces = Split () ;
  std::vector<std::string> words ;

  for (size_t i = 0 ; i < pieces.size () ; i++)
    words.push_back (m_Text.substr (pieces [i].Start, pieces [i].Length)) ;
  return (words) ;
}

RenderSettings OptionLine::Settings (void) const
{
  const std::vector<std::string> words = Words () ;
  RenderSettings        settings ;

  for (size_t i = 0 ; i < words.size () ; i++)
  {
    OptionReader        reader (false) ;
    reader.ReadLine (words [i]) ;
    const RenderSettings its = reader.Settings () ;
    for (RenderSettings::const_iterator it = its.begin () ; it != its.end () ; ++it)
      settings [it->first] = it->second ;
  }
  return (settings) ;
}

void OptionLine::Replace (const std::vector<std::string>& Names, const std::vector<std::string>& NewWords)
{
  const std::vector<Piece> pieces = Split () ;
  std::vector<bool>     goes (pieces.size (), false) ;
  size_t                place = pieces.size () ;        // of the new words; behind the last piece: the end of the line
  size_t                pos = 0 ;
  bool                  any = !NewWords.empty () ;
  std::string           text ;
  std::string           added ;

  for (size_t i = 0 ; i < pieces.size () ; i++)
  {
    OptionReader        reader (false) ;
    reader.ReadLine (m_Text.substr (pieces [i].Start, pieces [i].Length)) ;
    goes [i] = SetsOneOf (reader.Settings (), Names) ;
    if (goes [i] && place == pieces.size ())
      place = i ;
    if (reader.NamesFile ())
      place = pieces.size () ;
    any = any || goes [i] ;
  }
  if (!any)
    return ;
  for (size_t i = 0 ; i < NewWords.size () ; i++)
    AppendWord (added, NewWords [i]) ;

  for (size_t i = 0 ; i < pieces.size () ; i++)
  {
    text += m_Text.substr (pos, pieces [i].Start - pos) ;
    pos = pieces [i].Start + pieces [i].Length ;
    if (!goes [i])
      AppendWord (text, m_Text.substr (pieces [i].Start, pieces [i].Length)) ;
    else if (i == place && !added.empty ())
      AppendWord (text, added) ;
    else
    {
      // the space in front of the word stays, the one behind it goes
      while (pos < m_Text.size () && IsSpace (m_Text [pos]))
        pos++ ;
      if (pos >= m_Text.size ())
        TrimRight (text) ;
    }
  }
  text += m_Text.substr (pos) ;
  if (place == pieces.size () && !added.empty ())
  {
    TrimRight (text) ;
    AppendWord (text, added) ;
  }
  m_Text = text ;
}

RenderFiles FilesOfRender (const std::string& Defaults, const std::string& Preset, const std::string& Section, const std::string& Source)
{
  const size_t          separator = Source.find_last_of ("\\/") ;
  const std::string     name = separator != std::string::npos ? Source.substr (separator + 1) : Source ;
  const std::string     beside = separator != std::string::npos ? Source.substr (0, separator + 1) + "povray.ini" : std::string () ;
  RenderFiles           files ;

  if (IsFile (Defaults))
    files.Defaults = Defaults ;
  if (!Preset.empty () && strchr ("\\/", Preset [Preset.size () - 1]) == NULL)
    files.Preset = Preset + Section ;
  if (IsFile (beside))
    files.Beside = beside ;
  if (name.size () > 4 && _stricmp (name.c_str () + name.size () - 4, ".ini") == 0)
    files.Source = Source ;
  return (files) ;
}

RenderSettings ReadRenderSettings (const RenderFiles& Files, const std::string& Line, std::string& Error)
{
  const std::string     *const files [] = { &Files.Defaults, &Files.Preset, &Files.Beside, &Files.Source } ;
  OptionReader          reader (true) ;

  for (size_t i = 0 ; i < sizeof (files) / sizeof (files [0]) ; i++)
    if (!files [i]->empty ())
      reader.ReadFile (*files [i]) ;
  reader.ReadLine (Line) ;
  Error = reader.Error () ;
  return (reader.Settings ()) ;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// the fields

namespace
{

const int               MaxSize = 1000000 ;             // of the width and the height
const int               MaxPictures = 9999999 ;

const char              *const GroupSettings [pfCount][4] =
{
  { "Width", "Height" },
  { "Antialias", "Antialias_Threshold" },
  { "Output_To_File", "Output_File_Type" },
  { "Output_File_Name" },
  { "Start_Column", "Start_Row", "End_Column", "End_Row" },
  { "Continue_Trace" },
  { "Initial_Frame", "Final_Frame" },
  { "Initial_Clock", "Final_Clock" },
  { "Subset_Start_Frame", "Subset_End_Frame" },
  { "Cyclic_Animation" }
} ;

std::vector<std::string> SettingsOf (PictureFieldGroup Group)
{
  std::vector<std::string> names ;

  for (int i = 0 ; i < 4 && GroupSettings [Group][i] != NULL ; i++)
    names.push_back (GroupSettings [Group][i]) ;
  return (names) ;
}

bool Exists (const RenderSettings& Settings, const char *Name)
{
  return (Settings.find (Name) != Settings.end ()) ;
}

std::string Value (const RenderSettings& Settings, const char *Name, const std::string& Default)
{
  RenderSettings::const_iterator it = Settings.find (Name) ;

  return (it != Settings.end () ? it->second : Default) ;
}

bool IsOn (const RenderSettings& Settings, const char *Name, bool Default)
{
  return (Value (Settings, Name, Default ? "On" : "Off") == "On") ;
}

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

// a number as people write it, also with a comma; nothing else may stand in the field
bool IsNumber (const std::string& Field, double& Number)
{
  std::string           text = Trimmed (Field) ;
  char                  *end ;

  std::replace (text.begin (), text.end (), ',', '.') ;
  if (text.empty () || text.find_first_not_of ("0123456789+-.eE") != std::string::npos)
    return (false) ;
  Number = strtod (text.c_str (), &end) ;
  return (*end == '\0' && fabs (Number) < 1e30) ;
}

bool IsWhole (const std::string& Field, int From, int To, int& Number)
{
  const std::string     text = Trimmed (Field) ;

  if (text.empty () || text.size () > 9 || text.find_first_not_of ("0123456789") != std::string::npos)
    return (false) ;
  Number = atoi (text.c_str ()) ;
  return (Number >= From && Number <= To) ;
}

double NumberOf (const std::string& Field)
{
  double                number = 0 ;

  return (IsNumber (Field, number) ? number : 0) ;
}

// POV-Ray keeps these in single precision
bool SameNumber (const std::string& a, const std::string& b)
{
  const double          x = NumberOf (a) ;
  const double          y = NumberOf (b) ;

  return (fabs (x - y) <= 1e-5 * std::max (fabs (x), fabs (y))) ;
}

std::string Written (const std::string& Field)
{
  char                  text [64] ;

  _snprintf (text, sizeof (text) - 1, "%.9g", NumberOf (Field)) ;
  text [sizeof (text) - 1] = '\0' ;
  return (text) ;
}

int FirstPicture (const PictureFields& Fields)
{
  return ((int) NumberOf (Fields.FirstNumber)) ;
}

int LastPicture (const PictureFields& Fields)
{
  return (FirstPicture (Fields) + (int) NumberOf (Fields.Pictures) - 1) ;
}

// Where a part of the picture begins or ends, in pixels. Up to 1 the number is a part of the whole size; 1 itself is the
// first pixel for a beginning and everything for an end.
double Pixel (const std::string& Field, const std::string& Size, bool End)
{
  const double          number = NumberOf (Field) ;

  if (End)
    return (number <= 1 ? number * NumberOf (Size) : number) ;
  return (number < 1 ? number * NumberOf (Size) : number - 1) ;
}

bool IsPart (const PictureFields& Fields)
{
  return (Fields.Part && (Pixel (Fields.Left, Fields.Width, false) > 0 || Pixel (Fields.Top, Fields.Height, false) > 0 ||
                          Pixel (Fields.Right, Fields.Width, true) < NumberOf (Fields.Width) ||
                          Pixel (Fields.Bottom, Fields.Height, true) < NumberOf (Fields.Height))) ;
}

// a number between 0 and 1 is a part of the film; else it is the number of a picture
bool IsShare (const std::string& Field)
{
  return (NumberOf (Field) > 0 && NumberOf (Field) < 1) ;
}

bool IsSome (const PictureFields& Fields)
{
  return (Fields.Some && (IsShare (Fields.SomeFrom) || IsShare (Fields.SomeTo) || NumberOf (Fields.SomeFrom) > FirstPicture (Fields) ||
                          NumberOf (Fields.SomeTo) < LastPicture (Fields))) ;
}

std::string OutputName (const PictureFields& Fields)
{
  std::string           name = Trimmed (Fields.Folder) ;

  if (!name.empty () && strchr ("\\/:", name [name.size () - 1]) == NULL)
    name += '\\' ;
  return (name + Trimmed (Fields.FileName)) ;
}

// a word for the line: in quotes if anything in it would end it
std::string Quoted (const std::string& Name)
{
  for (size_t i = 0 ; i < Name.size () ; i++)
    if ((unsigned char) Name [i] <= ' ' || (unsigned char) Name [i] > '~' || strchr (";#'[]=", Name [i]) != NULL)
      return ('"' + Name + '"') ;
  return (Name) ;
}

bool SameFields (PictureFieldGroup Group, const PictureFields& a, const PictureFields& b)
{
  switch (Group)
  {
    case pfSize :       return (SameNumber (a.Width, b.Width) && SameNumber (a.Height, b.Height)) ;
    case pfSmooth :     return (a.Smooth == b.Smooth && (!a.Smooth || SameNumber (a.Threshold, b.Threshold))) ;
    case pfFileType :   return (a.FileType == b.FileType) ;
    case pfFileName :   return (OutputName (a) == OutputName (b)) ;
    case pfPart :       return (IsPart (a) == IsPart (b) &&
                                (!IsPart (a) || (SameNumber (a.Left, b.Left) && SameNumber (a.Top, b.Top) &&
                                                 SameNumber (a.Right, b.Right) && SameNumber (a.Bottom, b.Bottom)))) ;
    case pfContinue :   return (a.Continue == b.Continue) ;
    case pfPictures :   return (SameNumber (a.FirstNumber, b.FirstNumber) && SameNumber (a.Pictures, b.Pictures)) ;
    case pfClock :      return (SameNumber (a.FirstClock, b.FirstClock) && SameNumber (a.LastClock, b.LastClock)) ;
    case pfSome :       return (IsSome (a) == IsSome (b) && (!IsSome (a) || (SameNumber (a.SomeFrom, b.SomeFrom) && SameNumber (a.SomeTo, b.SomeTo)))) ;
    case pfLoop :       return (a.Loop == b.Loop) ;
    default :           return (true) ;
  }
}

// Before: what holds without these words
std::vector<std::string> WordsFor (PictureFieldGroup Group, const PictureFields& Fields, const PictureFields& Before)
{
  std::vector<std::string> words ;

  switch (Group)
  {
    case pfSize :
         words.push_back ("+W" + Written (Fields.Width)) ;
         words.push_back ("+H" + Written (Fields.Height)) ;
         break ;

    case pfSmooth :
         words.push_back (Fields.Smooth ? "+A" + Written (Fields.Threshold) : std::string ("-A")) ;
         break ;

    case pfFileType :
         words.push_back (Fields.FileType != 0 ? std::string ("+F") + Fields.FileType : std::string ("-F")) ;
         break ;

    case pfFileName :
         // (there is no switch for an empty name)
         words.push_back (OutputName (Fields).empty () ? std::string ("Output_File_Name=\"\"") : "+O" + Quoted (OutputName (Fields))) ;
         break ;

    case pfPart :
         words.push_back ("+SC" + (IsPart (Fields) ? Written (Fields.Left) : std::string ("0"))) ;
         words.push_back ("+SR" + (IsPart (Fields) ? Written (Fields.Top) : std::string ("0"))) ;
         words.push_back ("+EC" + (IsPart (Fields) ? Written (Fields.Right) : std::string ("1"))) ;
         words.push_back ("+ER" + (IsPart (Fields) ? Written (Fields.Bottom) : std::string ("1"))) ;
         break ;

    case pfContinue :
         words.push_back (Fields.Continue ? "+C" : "-C") ;
         break ;

    case pfPictures :
         if (!SameNumber (Fields.FirstNumber, Before.FirstNumber))
           words.push_back ("+KFI" + Written (Fields.FirstNumber)) ;
         words.push_back ("+KFF" + std::to_string ((long long) LastPicture (Fields))) ;
         break ;

    case pfClock :
         words.push_back ("+KI" + Written (Fields.FirstClock)) ;
         words.push_back ("+KF" + Written (Fields.LastClock)) ;
         break ;

    case pfSome :
         words.push_back ("+SF" + (IsSome (Fields) ? Written (Fields.SomeFrom) : std::to_string ((long long) FirstPicture (Fields)))) ;
         words.push_back ("+EF" + (IsSome (Fields) ? Written (Fields.SomeTo) : std::to_string ((long long) LastPicture (Fields)))) ;
         break ;

    case pfLoop :
         words.push_back (Fields.Loop ? "+KC" : "-KC") ;
         break ;

    default :
         break ;
  }
  return (words) ;
}

}

PictureFields FieldsOfSettings (const RenderSettings& Settings)
{
  PictureFields         fields ;
  int                   first = std::max (atoi (Value (Settings, "Initial_Frame", "1").c_str ()), 0) ;
  int                   last = std::max (atoi (Value (Settings, "Final_Frame", "1").c_str ()), first) ;
  const std::string     name = Value (Settings, "Output_File_Name", "") ;
  const size_t          separator = name.find_last_of ("\\/:") ;

  // what stands here for a setting that nobody makes is what POV-Ray does then
  fields.Width = Value (Settings, "Width", "160") ;
  fields.Height = Value (Settings, "Height", "120") ;
  fields.Smooth = IsOn (Settings, "Antialias", false) ;
  fields.Threshold = Value (Settings, "Antialias_Threshold", "0.3") ;

  fields.FileType = 0 ;
  if (IsOn (Settings, "Output_To_File", true))
    fields.FileType = Value (Settings, "Output_File_Type", "N") [0] ;
  if (fields.FileType == 'S')
    fields.FileType = 'B' ;
  fields.Folder = separator != std::string::npos ? name.substr (0, separator + 1) : std::string () ;
  fields.FileName = separator != std::string::npos ? name.substr (separator + 1) : name ;

  fields.Left = Value (Settings, "Start_Column", "0") ;
  fields.Top = Value (Settings, "Start_Row", "0") ;
  fields.Right = Value (Settings, "End_Column", "1") ;
  fields.Bottom = Value (Settings, "End_Row", "1") ;
  fields.Part = true ;
  fields.Part = IsPart (fields) ;
  fields.Continue = IsOn (Settings, "Continue_Trace", false) ;

  fields.FirstNumber = std::to_string ((long long) first) ;
  fields.Pictures = std::to_string ((long long) last - first + 1) ;
  fields.FirstClock = Value (Settings, "Initial_Clock", "0") ;
  fields.LastClock = Value (Settings, "Final_Clock", "1") ;
  fields.SomeFrom = Value (Settings, "Subset_Start_Frame", std::to_string ((long long) first)) ;
  fields.SomeTo = Value (Settings, "Subset_End_Frame", std::to_string ((long long) last)) ;
  fields.Some = true ;
  fields.Some = IsSome (fields) ;
  fields.Loop = IsOn (Settings, "Cyclic_Animation", false) ;
  return (fields) ;
}

std::string FieldsWrong (PictureFieldGroup Group, const PictureFields& Fields)
{
  int                   whole ;
  double                number ;
  double                other ;
  char                  text [160] ;

  switch (Group)
  {
    case pfSize :
         if (!IsWhole (Fields.Width, 1, MaxSize, whole) || !IsWhole (Fields.Height, 1, MaxSize, whole))
           return ("The width and the height are whole numbers from 1 to 1000000.") ;
         break ;

    case pfSmooth :
         if (Fields.Smooth && (!IsNumber (Fields.Threshold, number) || number < 0 || number > 1))
           return ("The threshold is a number from 0 to 1, such as 0.3. The smaller it is, the smoother are the edges.") ;
         break ;

    case pfFileName :
         if (Fields.FileName.find_first_of ("\\/:*?\"<>|") != std::string::npos)
           return ("The name of a file cannot contain any of these characters: \\ / : * ? \" < > |") ;
         if (Fields.Folder.find_first_of ("*?\"<>|") != std::string::npos)
           return ("The name of a folder cannot contain any of these characters: * ? \" < > |") ;
         break ;

    case pfPart :
         if (!Fields.Part)
           break ;
         if (!IsNumber (Fields.Left, number) || number < 0 || !IsNumber (Fields.Top, number) || number < 0 ||
             !IsNumber (Fields.Right, number) || number < 0 || !IsNumber (Fields.Bottom, number) || number < 0)
           return ("Left, top, right and bottom are numbers: up to 1 they are a part of the width or the height, above 1 pixels.") ;
         if (Pixel (Fields.Left, Fields.Width, false) >= Pixel (Fields.Right, Fields.Width, true) ||
             Pixel (Fields.Top, Fields.Height, false) >= Pixel (Fields.Bottom, Fields.Height, true))
           return ("The part ends before it begins: the right edge must be to the right of the left one, and the bottom below the top.") ;
         if (Pixel (Fields.Right, Fields.Width, true) > NumberOf (Fields.Width) || Pixel (Fields.Bottom, Fields.Height, true) > NumberOf (Fields.Height))
         {
           _snprintf (text, sizeof (text), "The part goes beyond the picture, which has %s x %s pixels.",
                      Written (Fields.Width).c_str (), Written (Fields.Height).c_str ()) ;
           return (text) ;
         }
         break ;

    case pfPictures :
         if (!IsWhole (Fields.Pictures, 1, MaxPictures, whole))
           return ("The number of pictures is a whole number from 1 to 9999999.") ;
         break ;

    case pfClock :
         if (!IsNumber (Fields.FirstClock, number) || !IsNumber (Fields.LastClock, number))
           return ("The values of the clock are numbers, such as 0 for the first picture and 1 for the last.") ;
         break ;

    case pfSome :
         if (!Fields.Some)
           break ;
         if (!IsNumber (Fields.SomeFrom, number) || !IsNumber (Fields.SomeTo, other) || number < 0 || other < 0 ||
             (!IsShare (Fields.SomeFrom) && (number != floor (number) || number > LastPicture (Fields))) ||
             (!IsShare (Fields.SomeTo) && (other != floor (other) || other > LastPicture (Fields))) ||
             (IsShare (Fields.SomeFrom) == IsShare (Fields.SomeTo) && number > other))
         {
           _snprintf (text, sizeof (text), "The pictures to render are numbers from %d to %d, and the first is not above the last.",
                      FirstPicture (Fields), LastPicture (Fields)) ;
           return (text) ;
         }
         break ;

    default :
         break ;
  }
  return (std::string ()) ;
}

void FieldsIntoLine (PictureFieldGroup Group, const PictureFields& Fields, const RenderFiles& Files, OptionLine& Line)
{
  const std::vector<std::string> names = SettingsOf (Group) ;
  OptionLine            rest = Line ;
  std::string           error ;

  rest.Replace (names, std::vector<std::string> ()) ;
  const PictureFields before = FieldsOfSettings (ReadRenderSettings (Files, rest.Text (), error)) ;
  if (SameFields (Group, Fields, before))
    Line = rest ;
  else
    Line.Replace (names, WordsFor (Group, Fields, before)) ;
}

std::string ChoiceOverLine (const std::string& IniFile, OptionLine& Line)
{
  const std::vector<std::string> words = Line.Words () ;
  std::vector<std::string> names ;
  std::string           error ;
  std::string           gone ;

  const RenderSettings chosen = ReadRenderSettings (RenderFiles (IniFile), std::string (), error) ;
  for (RenderSettings::const_iterator it = chosen.begin () ; it != chosen.end () ; ++it)
    names.push_back (it->first) ;
  for (size_t i = 0 ; i < words.size () ; i++)
    if (SetsOneOf (OptionLine (words [i]).Settings (), names))
      AppendWord (gone, words [i]) ;
  Line.Replace (names, std::vector<std::string> ()) ;
  return (gone) ;
}

}
