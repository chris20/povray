//******************************************************************************
///
/// @file windows/pvqueue.h
///
/// The file queue: the files that wait to be rendered, and when the next of them
/// starts. No window and no pvengine globals, so that the tests can use it.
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

#ifndef POVRAY_WINDOWS_PVQUEUE_H
#define POVRAY_WINDOWS_PVQUEUE_H

#include <string>
#include <vector>

namespace povwin
{

// Whenever nothing renders, the program takes the first file of the queue and renders it, if the user has set it to do
// so by itself ("Render queued files automatically"). Some files start without that setting, because the user asked for
// just that: a file dropped on the window to be rendered at once, or every file in the queue after "Start the Queue".
// These stand in front of the others; AtOnce () is how many they are. When the user stops a render, those left of them
// become files like the others: they wait.
class FileQueue
{
  public:
    enum { MaxFiles = 512 } ;

    FileQueue (void) : m_AtOnce (0) {}

    int Count (void) const { return ((int) m_Files.size ()) ; }
    int AtOnce (void) const { return (m_AtOnce) ; }
    const std::string& File (int Index) const { return (m_Files [Index]) ; }

    // A file for the end of the queue; one to be rendered at once goes behind those that are to start at once already.
    // False: the queue is full.
    bool Add (const std::string& File, bool AtOnce) ;

    // Whether a file starts now that nothing renders. ByItself: the user's setting.
    bool Ready (bool ByItself) const ;

    // The first file, which leaves the queue; empty when there is none.
    std::string Take (void) ;

    // The user takes a file out. False: there is no such file.
    bool Remove (int Index) ;

    void Start (void) { m_AtOnce = Count () ; }
    void Stop (void) { m_AtOnce = 0 ; }
    void Clear (void) ;

  private:
    std::vector<std::string> m_Files ;
    int                 m_AtOnce ;
} ;

extern FileQueue TheFileQueue ;

// What happens to a scene or an INI file that is dropped on the program: [General] DropToEditor. Versions that know only
// 0 and 1 take 2 for 1. Every other file opens in the editor, whichever of the three is set.
enum
{
  dcRenderAtOnce,
  dcOpenInEditor,
  dcIntoQueue,
  dcCount
} ;

}

#endif // POVRAY_WINDOWS_PVQUEUE_H
