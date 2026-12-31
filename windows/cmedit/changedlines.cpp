//******************************************************************************
///
/// @file windows/cmedit/changedlines.cpp
///
/// Where the lines of a text are after another program has changed it.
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

#include "changedlines.h"

#include <algorithm>
#include <utility>

typedef unsigned long long      TLineHash ;
typedef std::vector<TLineHash>  TLineHashes ;

// A number for the text of each line, without its blanks. (That two different lines have the same one won't happen in practice, and
// a bookmark on the wrong line would be all that comes of it.)
static TLineHashes HashLines (const std::string &Text)
{
  const TLineHash       start = 14695981039346656037ull ;           // FNV-1a
  TLineHash             hash = start ;
  TLineHashes           lines ;

  for (size_t i = 0 ; i < Text.size () ; i++)
  {
    const unsigned char c = (unsigned char) Text [i] ;

    if (c == '\n' || (c == '\r' && (i + 1 == Text.size () || Text [i + 1] != '\n')))
    {
      lines.push_back (hash) ;
      hash = start ;
    }
    else if (c > ' ')
      hash = (hash ^ c) * 1099511628211ull ;
  }
  lines.push_back (hash) ;
  return (lines) ;
}

// Finds the lines that are the same in two texts, in the same order. First those that both begin and end with. Of what is left the
// lines that each has exactly once: they can't be mistaken for each other, as all the lines with nothing but a brace can. And then
// the same between these.
class TSameLines
{
public:
  TSameLines (const TLineHashes &First, const TLineHashes &Second) : A (First), B (Second), InB (First.size (), -1)
  {
    Match (0, (int) A.size (), 0, (int) B.size (), 50) ;
  }

  // for each line of the first text the same one in the second, or -1
  const std::vector<int> &Lines (void) const { return (InB) ; }

private:
  // a line of the first text and the same one in the second
  struct TPair
  {
    int       A, B ;
  } ;

  void Match (int FromA, int ToA, int FromB, int ToB, int Depth)
  {
    while (FromA < ToA && FromB < ToB && A [FromA] == B [FromB])
      InB [FromA++] = FromB++ ;
    while (FromA < ToA && FromB < ToB && A [ToA - 1] == B [ToB - 1])
      InB [--ToA] = --ToB ;
    if (FromA == ToA || FromB == ToB || Depth == 0)
      return ;

    const std::vector<TPair>    once = Once (FromA, ToA, FromB, ToB) ;

    if (once.empty ())
      return ;
    for (const TPair &pair : once)
    {
      Match (FromA, pair.A, FromB, pair.B, Depth - 1) ;
      InB [pair.A] = pair.B ;
      FromA = pair.A + 1 ;
      FromB = pair.B + 1 ;
    }
    Match (FromA, ToA, FromB, ToB, Depth - 1) ;
  }

  // the lines of a part of a text, those with the same text beside each other
  static std::vector<std::pair<TLineHash, int>> Sorted (const TLineHashes &Lines, int From, int To)
  {
    std::vector<std::pair<TLineHash, int>>      sorted ;

    sorted.reserve (To - From) ;
    for (int i = From ; i < To ; i++)
      sorted.push_back (std::make_pair (Lines [i], i)) ;
    std::sort (sorted.begin (), sorted.end ()) ;
    return (sorted) ;
  }

  // The lines that are there once in each part, as many of them as have the same order in both.
  std::vector<TPair> Once (int FromA, int ToA, int FromB, int ToB) const
  {
    const auto          a = Sorted (A, FromA, ToA), b = Sorted (B, FromB, ToB) ;
    std::vector<TPair>  once ;

    for (size_t i = 0, j = 0 ; i < a.size () && j < b.size () ; )
    {
      const TLineHash   text = std::min (a [i].first, b [j].first) ;
      const size_t      firstA = i, firstB = j ;

      while (i < a.size () && a [i].first == text)
        i++ ;
      while (j < b.size () && b [j].first == text)
        j++ ;
      if (i - firstA == 1 && j - firstB == 1)
        once.push_back (TPair { a [firstA].second, b [firstB].second }) ;
    }
    std::sort (once.begin (), once.end (), [] (const TPair &Left, const TPair &Right) { return (Left.A < Right.A) ; }) ;

    // the longest row of them in which the lines of B rise as well
    std::vector<int>    ends ;                      // for each length the row that ends first, by its last pair
    std::vector<int>    before (once.size ()) ;     // of each pair the one in front of it in its row

    for (int i = 0 ; i < (int) once.size () ; i++)
    {
      const auto at = std::lower_bound (ends.begin (), ends.end (), once [i].B, [&once] (int Pair, int Line) { return (once [Pair].B < Line) ; }) ;

      before [i] = at == ends.begin () ? -1 : *(at - 1) ;
      if (at == ends.end ())
        ends.push_back (i) ;
      else
        *at = i ;
    }

    std::vector<TPair>  row (ends.size ()) ;

    for (int i = ends.empty () ? -1 : ends.back (), n = (int) row.size () ; i >= 0 ; i = before [i])
      row [--n] = once [i] ;
    return (row) ;
  }

  const TLineHashes     &A, &B ;
  std::vector<int>      InB ;
} ;

std::vector<TLineNow> LinesNow (const std::string &Before, const std::string &Now)
{
  const TLineHashes     before = HashLines (Before), now = HashLines (Now) ;
  const TSameLines      same (before, now) ;
  const std::vector<int> &lines = same.Lines () ;
  const int             count = (int) lines.size (), last = (int) now.size () - 1 ;
  std::vector<TLineNow> result ;

  result.reserve (count) ;
  for (int i = 0, next = 0 ; i < count ; i++)
  {
    // The lines from here to the next one that is still there: as many as there are lines now in their place have another text,
    // and the rest of them is gone.
    int place = result.empty () ? 0 : result.back ().Line + (result.back ().Gone ? 0 : 1) ;

    for (next = i ; next < count && lines [next] < 0 ; next++)
      ;
    const int end = next < count ? lines [next] : last + 1 ;
    for ( ; i < next ; i++)
      if (place < end)
        result.push_back (TLineNow { place++, false }) ;
      else
        result.push_back (TLineNow { std::min (place, last), true }) ;
    if (i < count)
      result.push_back (TLineNow { lines [i], false }) ;
  }
  return (result) ;
}
