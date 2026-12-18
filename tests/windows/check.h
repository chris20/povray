//******************************************************************************
///
/// @file tests/windows/check.h
///
/// A minimal check library for the console tests of POV-Ray for Windows' GUI
/// logic: CHECK, CHECK_EQ and CHECK_NEAR, and test groups that register
/// themselves, so that a new test file needs no change to any shared file.
/// Standard C++ only; it may be included before or after <windows.h>.
/// main () is in main.cpp.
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

#ifndef POVWIN_TESTS_CHECK_H
#define POVWIN_TESTS_CHECK_H

// Usage, in any .cpp file of the test program:
//
//   #include "check.h"
//
//   TEST_GROUP (TabMove)               // the name is a C++ identifier, unique in the program
//   {
//     CHECK_CONTEXT ("count %d", 5) ;  // optional: printed with every failure until changed
//     CHECK (TabMoveValid (5, 1, 1, 4)) ;
//     CHECK_EQ (ScaleForDpi (2, 120), 3) ;
//     CHECK_NEAR (Contrast (a, b), 21.0, 1e-9) ;
//   }
//
// Each macro counts one check, prints file, line, the expression and (for CHECK_EQ and CHECK_NEAR) both values
// when it fails, and returns true if the check passed, so a group can stop early: if (!CHECK (p != NULL)) return ;
// The context is reset when each group starts.

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace povwintest
{

typedef void (*GroupFunction) (void) ;

struct Group
{
  const char    *Name ;
  GroupFunction Function ;
  const char    *File ;
} ;

// Function-local statics, so that registration from any file's static initialisers works whatever their order.
inline std::vector<Group>& Groups (void)
{
  static std::vector<Group> groups ;
  return (groups) ;
}

struct Counts
{
  long          Checks ;
  long          Failures ;
} ;

inline Counts& Count (void)
{
  static Counts counts = { 0, 0 } ;
  return (counts) ;
}

inline std::string& ContextText (void)
{
  static std::string text ;
  return (text) ;
}

struct Registrar
{
  Registrar (const char *Name, GroupFunction Function, const char *File)
  {
    Group g = { Name, Function, File } ;
    Groups ().push_back (g) ;
  }
} ;

inline void SetContext (const char *Format, ...)
{
  char        buffer [512] ;
  va_list     args ;

  va_start (args, Format) ;
  vsnprintf (buffer, sizeof (buffer), Format, args) ;
  va_end (args) ;
  buffer [sizeof (buffer) - 1] = '\0' ;
  ContextText () = buffer ;
}

// Printing values. bool as true/false, characters as their code and the character, C strings quoted with
// non-printable bytes escaped, enumerations as their number, anything with operator<< through it, and anything else
// as "(no text form)".

template <class T> class CanStream
{
  template <class U> static auto Test (int) -> decltype (std::declval<std::ostream&> () << std::declval<const U&> (), std::true_type ()) ;
  template <class> static std::false_type Test (...) ;
public:
  static const bool value = decltype (Test<T> (0))::value ;
} ;

inline std::string Quote (const char *s)
{
  if (s == NULL)
    return ("(null)") ;
  std::string out = "\"" ;
  for (const unsigned char *p = (const unsigned char *) s ; *p != '\0' ; p++)
  {
    char buffer [8] ;
    if (*p == '"' || *p == '\\')
    {
      out += '\\' ;
      out += (char) *p ;
    }
    else if (*p == '\n')
      out += "\\n" ;
    else if (*p == '\r')
      out += "\\r" ;
    else if (*p == '\t')
      out += "\\t" ;
    else if (*p < 0x20 || *p >= 0x7f)
    {
      snprintf (buffer, sizeof (buffer), "\\x%02x", *p) ;
      out += buffer ;
    }
    else
      out += (char) *p ;
  }
  return (out + "\"") ;
}

inline std::string Quote (const wchar_t *s)
{
  if (s == NULL)
    return ("(null)") ;
  std::string out = "L\"" ;
  for (const wchar_t *p = s ; *p != L'\0' ; p++)
  {
    char buffer [12] ;
    if (*p >= 0x20 && *p < 0x7f && *p != L'"' && *p != L'\\')
      out += (char) *p ;
    else
    {
      snprintf (buffer, sizeof (buffer), "\\u%04x", (unsigned) *p) ;
      out += buffer ;
    }
  }
  return (out + "\"") ;
}

template <class T> std::string ShowOther (const T& v, std::true_type /* enum */, std::false_type)
{
  std::ostringstream s ;
  s << (long long) v ;
  return (s.str ()) ;
}

template <class T> std::string ShowOther (const T& v, std::false_type, std::true_type /* streamable */)
{
  std::ostringstream s ;
  s.precision (17) ;
  s << v ;
  return (s.str ()) ;
}

template <class T> std::string ShowOther (const T&, std::false_type, std::false_type)
{
  return ("(no text form)") ;
}

template <class T> std::string Show (const T& v)
{
  return (ShowOther (v, std::integral_constant<bool, std::is_enum<T>::value> (),
                        std::integral_constant<bool, !std::is_enum<T>::value && CanStream<T>::value> ())) ;
}

inline std::string Show (bool v)                  { return (v ? "true" : "false") ; }
inline std::string Show (const char *v)           { return (Quote (v)) ; }
inline std::string Show (char *v)                 { return (Quote (v)) ; }
inline std::string Show (const wchar_t *v)        { return (Quote (v)) ; }
inline std::string Show (wchar_t *v)              { return (Quote (v)) ; }
inline std::string Show (const std::string& v)    { return (Quote (v.c_str ())) ; }
inline std::string Show (const std::wstring& v)   { return (Quote (v.c_str ())) ; }

inline std::string ShowCharacter (int code, bool printable)
{
  char buffer [32] ;
  if (printable)
    snprintf (buffer, sizeof (buffer), "%d '%c'", code, (char) code) ;
  else
    snprintf (buffer, sizeof (buffer), "%d", code) ;
  return (buffer) ;
}

inline std::string Show (char v)                  { return (ShowCharacter ((unsigned char) v, (unsigned char) v >= 0x20 && (unsigned char) v < 0x7f)) ; }
inline std::string Show (signed char v)           { return (ShowCharacter (v, false)) ; }
inline std::string Show (unsigned char v)         { return (ShowCharacter (v, false)) ; }
inline std::string Show (wchar_t v)               { return (ShowCharacter ((int) v, v >= 0x20 && v < 0x7f)) ; }

// Equality. Two C strings (char or wchar_t) compare by content, a null pointer equal only to a null pointer;
// everything else with ==.

template <class A, class B> bool Equal (const A& a, const B& b) { return (a == b) ; }

inline bool EqualText (const char *a, const char *b)       { return (a == NULL || b == NULL ? a == b : strcmp (a, b) == 0) ; }
inline bool EqualText (const wchar_t *a, const wchar_t *b) { return (a == NULL || b == NULL ? a == b : wcscmp (a, b) == 0) ; }
inline bool Equal (const char *a, const char *b)           { return (EqualText (a, b)) ; }
inline bool Equal (char *a, char *b)                       { return (EqualText (a, b)) ; }
inline bool Equal (const char *a, char *b)                 { return (EqualText (a, b)) ; }
inline bool Equal (char *a, const char *b)                 { return (EqualText (a, b)) ; }
inline bool Equal (const wchar_t *a, const wchar_t *b)     { return (EqualText (a, b)) ; }
inline bool Equal (wchar_t *a, wchar_t *b)                 { return (EqualText (a, b)) ; }
inline bool Equal (const wchar_t *a, wchar_t *b)           { return (EqualText (a, b)) ; }
inline bool Equal (wchar_t *a, const wchar_t *b)           { return (EqualText (a, b)) ; }

inline void PrintFailure (const char *File, int Line, const char *What)
{
  printf ("FAIL %s(%d): %s\n", File, Line, What) ;
  if (!ContextText ().empty ())
    printf ("     context: %s\n", ContextText ().c_str ()) ;
}

inline bool Check (bool Passed, const char *File, int Line, const char *Expression)
{
  Count ().Checks++ ;
  if (Passed)
    return (true) ;
  Count ().Failures++ ;
  std::string what = std::string ("CHECK (") + Expression + ")" ;
  PrintFailure (File, Line, what.c_str ()) ;
  return (false) ;
}

template <class A, class B> bool CheckEqual (const A& a, const B& b, const char *File, int Line, const char *TextA, const char *TextB)
{
  Count ().Checks++ ;
  if (Equal (a, b))
    return (true) ;
  Count ().Failures++ ;
  std::string what = std::string ("CHECK_EQ (") + TextA + ", " + TextB + ")" ;
  PrintFailure (File, Line, what.c_str ()) ;
  printf ("     left:  %s\n     right: %s\n", Show (a).c_str (), Show (b).c_str ()) ;
  return (false) ;
}

inline bool CheckNear (double a, double b, double Tolerance, const char *File, int Line, const char *TextA, const char *TextB)
{
  Count ().Checks++ ;
  // NaN on either side fails: no comparison with NaN is true
  if (std::fabs (a - b) <= Tolerance)
    return (true) ;
  Count ().Failures++ ;
  std::string what = std::string ("CHECK_NEAR (") + TextA + ", " + TextB + ")" ;
  PrintFailure (File, Line, what.c_str ()) ;
  printf ("     left:  %.17g\n     right: %.17g\n     difference %.3g, tolerance %.3g\n", a, b, std::fabs (a - b), Tolerance) ;
  return (false) ;
}

} // namespace povwintest

#define CHECK(condition)             (::povwintest::Check (!!(condition), __FILE__, __LINE__, #condition))
#define CHECK_EQ(a, b)               (::povwintest::CheckEqual ((a), (b), __FILE__, __LINE__, #a, #b))
#define CHECK_NEAR(a, b, tolerance)  (::povwintest::CheckNear ((double) (a), (double) (b), (double) (tolerance), __FILE__, __LINE__, #a, #b))
#define CHECK_CONTEXT(...)           (::povwintest::SetContext (__VA_ARGS__))

// TEST_GROUP (Name) { body } defines a group and registers it before main () runs. The function and the registrar
// have internal linkage, so two files may use the same helper names; main () reports two groups of the same name.
#define TEST_GROUP(name) \
  static void TestGroup_##name (void) ; \
  static ::povwintest::Registrar TestGroupRegistrar_##name (#name, TestGroup_##name, __FILE__) ; \
  static void TestGroup_##name (void)

#endif // POVWIN_TESTS_CHECK_H
