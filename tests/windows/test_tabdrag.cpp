//******************************************************************************
///
/// @file tests/windows/test_tabdrag.cpp
///
/// Tests of the editor's tab reorder model in windows/cmedit/tabdrag.h:
/// TabMoveValid and TabModelMove.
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

#include "cmedit/tabdrag.h"

#include <string>

#include "check.h"

// The rule (tabdrag.h): of Count tabs the first Fixed never move and are not drop targets. A move is valid when
// Fixed >= 0, both From and To lie in [Fixed, Count) and From differs from To. A move takes the tab at From out and
// puts it back so that it ends at index To; the tabs between shift by one place. An invalid move, or no array, changes
// nothing and returns false. The expected orders below are worked out by hand from that rule.

namespace
{

struct ValidCase
{
  int         Count ;
  int         Fixed ;
  int         From ;
  int         To ;
  bool        Expected ;
} ;

const ValidCase ValidCases [] =
{
  { 5,  1, 1, 4, true  },     // first movable tab to the end
  { 5,  1, 4, 1, true  },     // last tab to the first movable place
  { 5,  1, 2, 3, true  },     // neighbours
  { 5,  1, 3, 2, true  },
  { 5,  1, 0, 2, false },     // the fixed tab cannot move
  { 5,  1, 2, 0, false },     // nor be a drop target
  { 5,  1, 2, 2, false },     // no move
  { 5,  1, 5, 2, false },     // From past the end
  { 5,  1, 2, 5, false },     // To past the end
  { 5,  1, -1, 2, false },
  { 5,  1, 2, -1, false },
  { 5,  0, 0, 4, true  },     // no fixed tabs: index 0 moves too
  { 5,  0, 4, 0, true  },
  { 5, -1, 0, 1, false },     // a negative number of fixed tabs is invalid
  { 6,  1, 5, 1, true  },
  { 2,  1, 1, 1, false },     // one movable tab: nowhere to go
  { 3,  1, 1, 2, true  },     // two movable tabs
  { 2,  0, 1, 0, true  },
  { 1,  1, 0, 0, false },     // only the fixed tab
  { 0,  0, 0, 0, false },     // no tabs
  { 5,  5, 4, 3, false },     // every tab fixed
  { 5,  2, 1, 3, false },     // two fixed tabs: index 1 is fixed
  { 5,  2, 2, 4, true  },
} ;

struct MoveCase
{
  int         From ;
  int         To ;
  bool        Expected ;
  const char  *Order ;        // the six tabs afterwards; tab 0 is fixed
} ;

const MoveCase MoveCases [] =
{
  { 1, 5, true,  "0 2 3 4 5 1" },
  { 5, 1, true,  "0 5 1 2 3 4" },
  { 2, 3, true,  "0 1 3 2 4 5" },
  { 3, 2, true,  "0 1 3 2 4 5" },
  { 1, 2, true,  "0 2 1 3 4 5" },
  { 4, 1, true,  "0 4 1 2 3 5" },
  { 2, 4, true,  "0 1 3 4 2 5" },
  { 4, 5, true,  "0 1 2 3 5 4" },
  { 0, 3, false, "0 1 2 3 4 5" },     // fixed tab: unchanged
  { 3, 0, false, "0 1 2 3 4 5" },
  { 2, 2, false, "0 1 2 3 4 5" },
  { 2, 6, false, "0 1 2 3 4 5" },
} ;

const int TabCount = 6 ;

template <class T> std::string Order (const T *Items, int Count)
{
  std::string s ;
  for (int i = 0 ; i < Count ; i++)
  {
    if (i > 0)
      s += ' ' ;
    s += std::to_string (Items [i]) ;
  }
  return (s) ;
}

void Fill (int *Items, int Count)
{
  for (int i = 0 ; i < Count ; i++)
    Items [i] = i ;
}

// what EditorListRemove needs of an editor: its place in the list
struct Numbered
{
  int         m_Index ;
  char        Name ;
} ;

void Fill (Numbered *Items, Numbered **List, int Count)
{
  for (int i = 0 ; i < Count ; i++)
  {
    Items [i].m_Index = i ;
    Items [i].Name = (char) ('a' + i) ;
    List [i] = Items + i ;
  }
}

// the editors that are left, each as its name and the number it has
std::string Numbers (Numbered * const *Items, int Count)
{
  std::string s ;
  for (int i = 0 ; i < Count ; i++)
    s += (i > 0 ? " " : "") + std::string (1, Items [i]->Name) + std::to_string (Items [i]->m_Index) ;
  return (s) ;
}

} // namespace

TEST_GROUP (TabMoveValid)
{
  for (size_t i = 0 ; i < sizeof (ValidCases) / sizeof (ValidCases [0]) ; i++)
  {
    const ValidCase& c = ValidCases [i] ;
    CHECK_CONTEXT ("TabMoveValid (%d, %d, %d, %d)", c.Count, c.Fixed, c.From, c.To) ;
    CHECK_EQ (TabMoveValid (c.Count, c.Fixed, c.From, c.To), c.Expected) ;
  }
}

TEST_GROUP (TabModelMove)
{
  int         items [TabCount] ;

  for (size_t i = 0 ; i < sizeof (MoveCases) / sizeof (MoveCases [0]) ; i++)
  {
    const MoveCase& c = MoveCases [i] ;
    Fill (items, TabCount) ;
    CHECK_CONTEXT ("TabModelMove (6 tabs, 1 fixed, %d, %d)", c.From, c.To) ;
    CHECK_EQ (TabModelMove (items, TabCount, 1, c.From, c.To), c.Expected) ;
    CHECK_EQ (Order (items, TabCount), std::string (c.Order)) ;
  }

  CHECK_CONTEXT ("TabModelMove with no array") ;
  CHECK_EQ (TabModelMove ((int *) NULL, TabCount, 1, 1, 2), false) ;

  // no fixed tab: the first tab may move
  int two [2] = { 0, 1 } ;
  CHECK_CONTEXT ("TabModelMove (2 tabs, 0 fixed, 0, 1)") ;
  CHECK_EQ (TabModelMove (two, 2, 0, 0, 1), true) ;
  CHECK_EQ (Order (two, 2), std::string ("1 0")) ;

  // items that are not plain numbers move whole
  std::string names [4] = { "Messages", "a.pov", "b.inc", "c.ini" } ;
  CHECK_CONTEXT ("TabModelMove of names, 3 to 1") ;
  CHECK_EQ (TabModelMove (names, 4, 1, 3, 1), true) ;
  CHECK_EQ (names [0] + "|" + names [1] + "|" + names [2] + "|" + names [3], std::string ("Messages|c.ini|a.pov|b.inc")) ;

  // Every valid move of six tabs keeps every tab exactly once, leaves the fixed tab in place, puts the moved tab at
  // To, and the move from To back to From restores the order. One check over all 20 valid pairs.
  int bad = 0 ;
  int badFrom = 0 ;
  int badTo = 0 ;
  int moves = 0 ;
  for (int from = 1 ; from < TabCount ; from++)
  {
    for (int to = 1 ; to < TabCount ; to++)
    {
      if (from == to)
        continue ;
      moves++ ;
      Fill (items, TabCount) ;
      bool ok = TabModelMove (items, TabCount, 1, from, to) && items [0] == 0 && items [to] == from ;
      int seen = 0 ;
      for (int i = 0 ; i < TabCount ; i++)
        if (items [i] >= 0 && items [i] < TabCount)
          seen |= 1 << items [i] ;
      ok = ok && seen == (1 << TabCount) - 1 ;
      ok = ok && TabModelMove (items, TabCount, 1, to, from) && Order (items, TabCount) == "0 1 2 3 4 5" ;
      if (!ok && bad++ == 0)
      {
        badFrom = from ;
        badTo = to ;
      }
    }
  }
  CHECK_CONTEXT ("all moves of 6 tabs and back, first that fails %d to %d", badFrom, badTo) ;
  CHECK_EQ (moves, 20) ;
  CHECK_EQ (bad, 0) ;
}

// EditorListRemove (tabdrag.h) takes one editor out of the list: those after it move up by one, and every editor that is
// left has its own place as its number. An index outside the list, or no list, changes nothing and returns false.

TEST_GROUP (EditorListRemove)
{
  static const struct { int Index ; bool Expected ; const char *Left ; } cases [] =
  {
    {  0, true,  "b0 c1 d2 e3" },
    {  2, true,  "a0 b1 d2 e3" },
    {  4, true,  "a0 b1 c2 d3" },
    {  5, false, "a0 b1 c2 d3 e4" },
    { -1, false, "a0 b1 c2 d3 e4" },
  } ;
  Numbered    editors [5] ;
  Numbered    *list [5] ;
  int         count ;

  for (size_t i = 0 ; i < sizeof (cases) / sizeof (cases [0]) ; i++)
  {
    Fill (editors, list, count = 5) ;
    CHECK_CONTEXT ("EditorListRemove of %d", cases [i].Index) ;
    CHECK_EQ (EditorListRemove (list, count, cases [i].Index), cases [i].Expected) ;
    CHECK_EQ (Numbers (list, count), std::string (cases [i].Left)) ;
  }

  // every file but one closed, the last one first: the one that is left is the first
  Fill (editors, list, count = 5) ;
  for (int i = count - 1 ; i >= 0 ; i--)
    if (list [i]->Name != 'c')
      EditorListRemove (list, count, i) ;
  CHECK_CONTEXT ("all but one closed") ;
  CHECK_EQ (Numbers (list, count), std::string ("c0")) ;
  CHECK_EQ (EditorListRemove (list, count, 0), true) ;
  CHECK_EQ (count, 0) ;
  CHECK_EQ (EditorListRemove (list, count, 0), false) ;
  CHECK_EQ (EditorListRemove ((Numbered **) NULL, count, 0), false) ;
}
