//******************************************************************************
///
/// @file windows/pvoptline.h
///
/// The line of options for a render, word by word, and the fields of the window Picture Settings that stand for it.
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

#ifndef POVRAY_WINDOWS_PVOPTLINE_H
#define POVRAY_WINDOWS_PVOPTLINE_H

#include <map>
#include <string>
#include <vector>

namespace povwin
{

// The settings of a render: their names in an INI file, spelled as Create_Ini writes them ("Width", "Antialias_Threshold"),
// with their values ("800", "On"). The names of files stand without quotes. That of the picture is the name itself; in the others a
// $ or % may be written twice, as in an INI file.
typedef std::map<std::string, std::string> RenderSettings ;

// The line of options, as the user types it on the toolbar. What its words mean is asked of POV-Ray's own parser, so there
// is no second list of switches here.
class OptionLine
{
  public:
    explicit OptionLine (const std::string& Text = std::string ()) : m_Text (Text) {}

    const std::string& Text (void) const { return (m_Text) ; }

    // The pieces in which POV-Ray reads the line, each as it stands there, with its quotes.
    std::vector<std::string> Words (void) const ;

    // What the words themselves set. INI files that the line names are not read.
    RenderSettings Settings (void) const ;

    // Every word that sets one of these goes, and the new words come in the place of the first of them. If there was none, or
    // if an INI file is named behind that place (it could set the same once more), they come at the end. The rest of the line
    // stays as it is.
    void Replace (const std::vector<std::string>& Names, const std::vector<std::string>& NewWords) ;

  private:
    struct Piece
    {
      size_t            Start ;
      size_t            Length ;
    } ;

    std::vector<Piece> Split (void) const ;

    std::string         m_Text ;
} ;

// The INI files that a render reads before its line of options, in this order; empty: there is none.
struct RenderFiles
{
  RenderFiles (const std::string& Defaults = std::string (), const std::string& Preset = std::string ())
    : Defaults (Defaults), Preset (Preset) {}

  std::string           Defaults ;              // povray.ini of the settings folder
  std::string           Preset ;                // the file with the sizes, "name" or "name[section]"
  std::string           Beside ;                // povray.ini in the folder of the scene
  std::string           Source ;                // the file to render, if it is an INI file itself
} ;

// Defaults and povray.ini beside the scene count only if they are there. Preset, Section: as the user has chosen them.
RenderFiles FilesOfRender (const std::string& Defaults, const std::string& Preset, const std::string& Section, const std::string& Source) ;

// The settings which the files and then the line make together; of several for the same thing the last one counts, as for a render.
// Error: what POV-Ray would say about the first thing it cannot read, or else about the first that is probably a mistake, or nothing.
RenderSettings ReadRenderSettings (const RenderFiles& Files, const std::string& Line, std::string& Error) ;

// The fields of the window. Numbers are text, as the user types them.
struct PictureFields
{
  std::string           Width, Height ;
  bool                  Smooth ;
  std::string           Threshold ;
  char                  FileType ;              // the letter behind +F; 0: the picture is not saved
  std::string           Folder, FileName ;      // empty: the scene's own folder, the scene's name
  bool                  Part ;                  // only a part of the picture
  std::string           Left, Top, Right, Bottom ;
  bool                  Continue ;
  std::string           FirstNumber ;           // of the first picture; 1 unless an option says otherwise (no field of its own)
  std::string           Pictures ;              // how many; 1: no animation
  std::string           FirstClock, LastClock ;
  bool                  Some ;                  // only some of the pictures
  std::string           SomeFrom, SomeTo ;
  bool                  Loop ;
} ;

// The fields that belong together: their settings are written into the line together.
enum PictureFieldGroup { pfSize, pfSmooth, pfFileType, pfFileName, pfPart, pfContinue, pfPictures, pfClock, pfSome, pfLoop, pfCount } ;

PictureFields FieldsOfSettings (const RenderSettings& Settings) ;

// What is wrong with the fields of a group, in words for the user; nothing if they can be used.
std::string FieldsWrong (PictureFieldGroup Group, const PictureFields& Fields) ;

// The user has changed fields of a group (which can be used): the line gets the words for them, or loses those it has if the
// files and the rest of the line say the same without.
void FieldsIntoLine (PictureFieldGroup Group, const PictureFields& Fields, const RenderFiles& Files, OptionLine& Line) ;

// The user has chosen a size from a list, that is, a section of an INI file: what the line sets otherwise would undo the choice,
// so these words go. Returns them, in one piece, for a message.
std::string ChoiceOverLine (const std::string& IniFile, OptionLine& Line) ;

}

#endif // POVRAY_WINDOWS_PVOPTLINE_H
