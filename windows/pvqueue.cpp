//******************************************************************************
///
/// @file windows/pvqueue.cpp
///
/// The file queue (see pvqueue.h).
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

#include "pvqueue.h"

namespace povwin
{

FileQueue TheFileQueue ;

bool FileQueue::Add (const std::string& File, bool AtOnce)
{
  if (Count () >= MaxFiles)
    return (false) ;
  if (AtOnce)
    m_Files.insert (m_Files.begin () + m_AtOnce++, File) ;
  else
    m_Files.push_back (File) ;
  return (true) ;
}

bool FileQueue::Ready (bool ByItself) const
{
  return (m_AtOnce > 0 || (ByItself && Count () > 0)) ;
}

std::string FileQueue::Take (void)
{
  std::string           file ;

  if (Count () == 0)
    return (file) ;
  file.swap (m_Files.front ()) ;
  m_Files.erase (m_Files.begin ()) ;
  if (m_AtOnce > 0)
    m_AtOnce-- ;
  return (file) ;
}

bool FileQueue::Remove (int Index)
{
  if (Index < 0 || Index >= Count ())
    return (false) ;
  m_Files.erase (m_Files.begin () + Index) ;
  if (Index < m_AtOnce)
    m_AtOnce-- ;
  return (true) ;
}

void FileQueue::Clear (void)
{
  m_Files.clear () ;
  m_AtOnce = 0 ;
}

}
