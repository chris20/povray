// Hand-written Lexilla catalogue for a POV-Ray editor: replaces lexilla/src/Lexilla.cxx
// so that only the named lexers are linked. Provides the same static entry points
// (CreateLexer, GetLexerCount, GetLexerName, GetLexerFactory) declared in Lexilla.h.
// Build with the same flags as the lexers (LexerModule must match).

#include <cstring>
#include <vector>
#include <initializer_list>

#include "ILexer.h"
#include "Lexilla.h"
#include "LexerModule.h"
#include "CatalogueModules.h"

using namespace Lexilla;

extern const LexerModule lmPOV;    // lexilla/lexers/LexPOV.cxx   "pov"
extern const LexerModule lmProps;  // lexilla/lexers/LexProps.cxx "props" (INI files)
extern const LexerModule lmNull;   // lexilla/lexers/LexNull.cxx  "null"  (plain text)

namespace {

CatalogueModules catalogue;

void AddEachLexer() {
	if (catalogue.Count() > 0)
		return;
	catalogue.AddLexerModules({ &lmNull, &lmPOV, &lmProps });
}

}

extern "C" {

int LEXILLA_CALL GetLexerCount() {
	AddEachLexer();
	return static_cast<int>(catalogue.Count());
}

void LEXILLA_CALL GetLexerName(unsigned int index, char *name, int buflength) {
	AddEachLexer();
	*name = 0;
	const char *lexerName = catalogue.Name(index);
	if (static_cast<size_t>(buflength) > strlen(lexerName))
		strcpy(name, lexerName);
}

LexerFactoryFunction LEXILLA_CALL GetLexerFactory(unsigned int index) {
	AddEachLexer();
	return catalogue.Factory(index);
}

ILexer5 * LEXILLA_CALL CreateLexer(const char *name) {
	AddEachLexer();
	for (size_t i = 0; i < catalogue.Count(); i++) {
		if (0 == strcmp(catalogue.Name(i), name))
			return catalogue.Create(i);
	}
	return nullptr;
}

}
