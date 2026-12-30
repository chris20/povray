//******************************************************************************
///
/// @file tests/windows/test_queue.cpp
///
/// Tests of the file queue (windows/pvqueue.h).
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

#include "check.h"

// The rule (pvqueue.h): files leave the queue in the order in which they came, except that those to be rendered at once
// stand in front, in their own order. A file starts by itself only when the user has set that, or when it is one of
// those; a stop makes them wait like the others.

using namespace povwin ;

namespace
{

// the queue as one text: the files that start at once, a bar, the others
std::string Shown (const FileQueue& Queue)
{
  std::string           text ;

  for (int i = 0 ; i < Queue.Count () ; i++)
    text += (i == Queue.AtOnce () ? "| " : "") + Queue.File (i) + " " ;
  return (Queue.AtOnce () >= Queue.Count () ? text + "|" : text) ;
}

}

TEST_GROUP (QueueOrder)
{
  FileQueue             q ;

  CHECK_EQ (Shown (q), "|") ;
  CHECK (q.Take ().empty ()) ;

  CHECK (q.Add ("a", false)) ;
  CHECK (q.Add ("b", false)) ;
  CHECK (q.Add ("c", false)) ;
  CHECK_EQ (Shown (q), "| a b c ") ;
  CHECK_EQ (q.Take (), "a") ;
  CHECK_EQ (q.Take (), "b") ;
  CHECK_EQ (Shown (q), "| c ") ;
  CHECK (q.Add ("d", false)) ;
  CHECK_EQ (q.Take (), "c") ;
  CHECK_EQ (q.Take (), "d") ;
  CHECK_EQ (q.Count (), 0) ;
  CHECK (q.Take ().empty ()) ;
}

TEST_GROUP (QueueAtOnce)
{
  FileQueue             q ;

  // in front of the files that wait, but behind the others that are to start at once
  q.Add ("a", false) ;
  q.Add ("x", true) ;
  q.Add ("b", false) ;
  q.Add ("y", true) ;
  CHECK_EQ (Shown (q), "x y | a b ") ;
  CHECK_EQ (q.Take (), "x") ;
  CHECK_EQ (Shown (q), "y | a b ") ;
  CHECK_EQ (q.Take (), "y") ;
  CHECK_EQ (Shown (q), "| a b ") ;
  CHECK_EQ (q.Take (), "a") ;                          // (by itself, or because the user started it)
  CHECK_EQ (Shown (q), "| b ") ;
}

TEST_GROUP (QueueReady)
{
  FileQueue             q ;

  // an empty queue has nothing to start, whatever is set
  CHECK (!q.Ready (true)) ;
  CHECK (!q.Ready (false)) ;

  // files that wait start only when the user has set that
  q.Add ("a", false) ;
  q.Add ("b", false) ;
  CHECK (q.Ready (true)) ;
  CHECK (!q.Ready (false)) ;

  // one that was dropped to be rendered at once starts in either case, and takes none of the others with it
  q.Add ("x", true) ;
  CHECK (q.Ready (false)) ;
  CHECK_EQ (q.Take (), "x") ;
  CHECK (!q.Ready (false)) ;
  CHECK (q.Ready (true)) ;
}

TEST_GROUP (QueueStartAndStop)
{
  FileQueue             q ;

  // Start the Queue: every file in it now, not those that come later
  q.Add ("a", false) ;
  q.Add ("b", false) ;
  q.Start () ;
  q.Add ("c", false) ;
  CHECK_EQ (Shown (q), "a b | c ") ;
  CHECK (q.Ready (false)) ;
  CHECK_EQ (q.Take (), "a") ;
  CHECK (q.Ready (false)) ;

  // the user stops a render: what is left waits, in its place
  q.Stop () ;
  CHECK_EQ (Shown (q), "| b c ") ;
  CHECK (!q.Ready (false)) ;
  CHECK (q.Ready (true)) ;

  // started once more, it goes on from there
  q.Start () ;
  CHECK_EQ (Shown (q), "b c |") ;
  CHECK_EQ (q.Take (), "b") ;
  CHECK_EQ (q.Take (), "c") ;
  CHECK (!q.Ready (false)) ;
  CHECK (!q.Ready (true)) ;

  // an empty queue can be started and stopped without a trace: the next file waits
  q.Start () ;
  q.Stop () ;
  q.Start () ;
  q.Add ("d", false) ;
  CHECK_EQ (Shown (q), "| d ") ;

  q.Start () ;
  q.Clear () ;
  CHECK_EQ (Shown (q), "|") ;
  q.Add ("e", false) ;
  CHECK (!q.Ready (false)) ;
}

TEST_GROUP (QueueFull)
{
  FileQueue             q ;
  int                   taken = 0 ;

  for (int i = 0 ; i < FileQueue::MaxFiles ; i++)
    taken += q.Add ("file " + std::to_string (i), i % 2 == 1) ;
  CHECK_EQ (taken, FileQueue::MaxFiles) ;
  if (!CHECK_EQ (q.Count (), FileQueue::MaxFiles))
    return ;
  CHECK_EQ (q.AtOnce (), FileQueue::MaxFiles / 2) ;

  // the file is not taken, and nothing else changes
  CHECK (!q.Add ("one more", false)) ;
  CHECK (!q.Add ("one more", true)) ;
  CHECK_EQ (q.Count (), FileQueue::MaxFiles) ;
  CHECK_EQ (q.AtOnce (), FileQueue::MaxFiles / 2) ;
  CHECK_EQ (q.File (0), "file 1") ;
  CHECK_EQ (q.File (FileQueue::MaxFiles - 1), "file " + std::to_string (FileQueue::MaxFiles - 2)) ;

  CHECK_EQ (q.Take (), "file 1") ;
  CHECK (q.Add ("one more", false)) ;
  CHECK_EQ (q.File (FileQueue::MaxFiles - 1), "one more") ;
}

TEST_GROUP (QueueRemove)
{
  FileQueue             q ;

  // the user takes a file out: the others keep their order
  q.Add ("a", false) ;
  q.Add ("b", false) ;
  q.Add ("c", false) ;
  CHECK (q.Remove (1)) ;
  CHECK_EQ (Shown (q), "| a c ") ;
  CHECK (q.Remove (1)) ;
  CHECK_EQ (Shown (q), "| a ") ;

  // there is no such file
  CHECK (!q.Remove (1)) ;
  CHECK (!q.Remove (-1)) ;
  CHECK_EQ (Shown (q), "| a ") ;

  // one of those that start at once: the file behind them does not become one of them
  q.Add ("x", true) ;
  q.Add ("y", true) ;
  CHECK_EQ (Shown (q), "x y | a ") ;
  CHECK (q.Remove (0)) ;
  CHECK_EQ (Shown (q), "y | a ") ;
  CHECK (q.Remove (1)) ;
  CHECK_EQ (Shown (q), "y |") ;
  CHECK (q.Remove (0)) ;
  CHECK_EQ (Shown (q), "|") ;
  CHECK (!q.Remove (0)) ;
  q.Add ("b", false) ;
  CHECK (!q.Ready (false)) ;

  // the same file twice is two entries, and only the one in front starts at once
  q.Clear () ;
  q.Add ("s", false) ;
  q.Add ("s", true) ;
  CHECK_EQ (Shown (q), "s | s ") ;
  CHECK (q.Remove (1)) ;
  CHECK_EQ (Shown (q), "s |") ;
}
