//******************************************************************************
///
/// @file windows/pvcontinuefile.cpp
///
/// Continue an Unfinished Render: finds what is left of the picture that a render is
/// going to make. The rules, and the form of the file, are those of the engine's front
/// end (RenderFrontend::StartRender and ContinueBackup).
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

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "base/configbase.h"

#include "pvcontinue.h"

#include "base/fileinputoutput.h"
#include "base/path.h"
#include "frontend/animationprocessing.h"
#include "frontend/imageprocessing.h"
#include "frontend/renderfrontend.h"

// this must be the last file included
#include "base/povdebug.h"

namespace povwin
{

using namespace pov_base ;
using namespace pov_frontend ;

// a number in the header, its lowest byte first
static int Number (const unsigned char (&Bytes) [4])
{
  return (int (Bytes [0] | Bytes [1] << 8 | Bytes [2] << 16 | (unsigned int) Bytes [3] << 24)) ;
}

// Finds what the file of an unfinished render has of the picture whose size is in Facts.
static void LookInto (const Path& File, int BlockSize, ContinueFacts& Facts)
{
  IFileStream           file (File ().c_str ()) ;
  Backup_File_Header    header ;
  std::vector<StateBlock> blocks ;

  // The engine begins a new file if there is none, if another version of the program has written it, or if nothing has been rendered yet.
  Facts.Left = plNothing ;
  if (!file || !file.read (&header, sizeof (header)) || memcmp (header.sig, RENDER_STATE_SIG, sizeof (header.sig)) != 0 ||
      memcmp (header.ver, RENDER_STATE_VER, sizeof (header.ver)) != 0 || GetFileLength (File) <= POV_OFF_T (sizeof (header)))
    return ;
  if (memcmp (header.sizeSig, RENDER_STATE_SIZE_SIG, sizeof (header.sizeSig)) == 0)
  {
    Facts.BegunWidth = Number (header.size [0]) ;
    Facts.BegunHeight = Number (header.size [1]) ;
    if (Facts.BegunWidth != Facts.Width || Facts.BegunHeight != Facts.Height)
    {
      Facts.Left = plOther ;
      return ;
    }
  }
  try
  {
    for (;;)
    {
      POVMS_Message     msg ;
      msg.Read (file) ;
      StateBlock        block = { msg.TryGetInt (kPOVAttrib_PixelId, -1), -1, -1, -1, -1 } ;
      if (msg.GetIdentifier () == kPOVMsgIdent_PixelBlockSet)
      {
        block.Left = msg.GetInt (kPOVAttrib_Left) ;
        block.Top = msg.GetInt (kPOVAttrib_Top) ;
        block.Right = msg.GetInt (kPOVAttrib_Right) ;
        block.Bottom = msg.GetInt (kPOVAttrib_Bottom) ;
      }
      blocks.push_back (block) ;
    }
  }
  catch (std::exception&)
  {
    // the end of the file, or the place where a power cut has ended it: the engine uses what comes before as well
  }
  Facts.Left = BlocksLeft (blocks, Facts.Width, Facts.Height, BlockSize, Facts.Percent) ;
}

// a command of the render that the engine runs also when it finds the pictures finished: before all of them, before each, after all of them
static bool HasCommands (POVMS_Object& Options)
{
  for (POVMSType key : { kPOVAttrib_PreSceneCommand, kPOVAttrib_PreFrameCommand, kPOVAttrib_PostSceneCommand })
  {
    if (!Options.Exist (key))
      continue ;
    POVMS_Object        command ;
    Options.Get (key, command) ;
    if (!command.TryGetString (kPOVAttrib_CommandString, "").empty ())
      return (true) ;
  }
  return (false) ;
}

ContinueFacts FindUnfinished (POVMS_Object& Options)
{
  const int             width = Options.TryGetInt (kPOVAttrib_Width, 160) ;             // (the engine's own size, if no option names one)
  const int             height = Options.TryGetInt (kPOVAttrib_Height, 120) ;
  const int             firstFrame = Options.TryGetInt (kPOVAttrib_InitialFrame, 0) ;
  const int             lastFrame = Options.TryGetInt (kPOVAttrib_FinalFrame, 0) ;
  const bool            animation = firstFrame != lastFrame || firstFrame > 1 ;
  const bool            toFile = Options.TryGetBool (kPOVAttrib_OutputToFile, true) ;
  const bool            plain = Options.TryGetInt (kPOVAttrib_RenderPattern, 0) == 0 && Options.TryGetInt (kPOVAttrib_RenderBlockStep, 0) <= 1 &&
                                !Options.Exist (kPOVAttrib_Left) && !Options.Exist (kPOVAttrib_Top) &&
                                !Options.Exist (kPOVAttrib_Right) && !Options.Exist (kPOVAttrib_Bottom) ;
  const int             blockSize = plain ? std::min (std::max (Options.TryGetInt (kPOVAttrib_RenderBlockSize, 32), 4), std::max (width, height)) : 0 ;
  AnimationProcessing   frames (Options) ;
  ImageProcessing       names (1, 1) ;                  // for the names of the pictures
  const Path            named (Options.TryGetUCS2String (kPOVAttrib_OutputFile, "")) ;
  Path                  picture ;
  ContinueFacts         facts ;

  facts.Pictures = animation ? std::max (frames.GetTotalFramesToRender (), 1) : 1 ;
  facts.Finished = 0 ;
  facts.Percent = -1 ;
  facts.Width = width ;
  facts.Height = height ;
  facts.BegunWidth = 0 ;
  facts.BegunHeight = 0 ;
  facts.Commands = HasCommands (Options) ;
  for (;;)
  {
    bool                there ;

    if (toFile)
    {
      picture = names.GetOutputFilename (Options, animation ? frames.GetNominalFrameNumber () : 0, animation ? frames.GetFrameNumberDigits () : 0) ;
      there = GetFileLength (picture) > 0 ;
    }
    else
    {
      // A render that writes no picture: the file with its blocks has the name that is given for the picture, or else that of the scene.
      // It stands in the folder that comes with the picture's name, or else in the current one. The engine takes a picture that is named
      // and there for finished also now (StartRender () in renderfrontend.h), under the same name for every frame.
      picture = named ;
      if (picture.GetFile ().empty ())
        picture.SetFile (Path (Options.TryGetUCS2String (kPOVAttrib_InputFile, "object.pov")).GetFile ()) ;
      there = !named.GetFile ().empty () && GetFileLength (named) > 0 ;
    }
    facts.Name = UCS2toASCIIString (picture.GetFile ()) ;
    if (!there)
      break ;
    facts.Finished++ ;
    if (facts.Finished >= facts.Pictures)
      break ;
    frames.ComputeNextFrame () ;
  }

  if (facts.Finished >= facts.Pictures)
    facts.Left = plWhole ;
  else
  {
    picture.SetFile (GetFileName (picture) + ASCIItoUCS2String (".pov-state")) ;
    facts.Left = plNothing ;
    if (Options.TryGetBool (kPOVAttrib_BackupTrace, true))
      LookInto (picture, blockSize, facts) ;
  }
  return (facts) ;
}

}
