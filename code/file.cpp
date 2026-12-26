/*******************************************************************************
 *                                O P E N  T S
 *******************************************************************************
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright 2020-2024 Vanilla Conquer contributors
 * Copyright 2026 OpenTS contributors
 *
 * Contains material derived from Vanilla Conquer
 * (https://github.com/TheAssemblyArmada/Vanilla-Conquer).
 * Modified by OpenTS contributors, 2026.
 * See LICENSE.md for applicable additional terms and warranty disclaimers.
 ******************************************************************************/

#include "always.h"

#include "file.h"

#include <cstring>
#include <string>

#if defined(__APPLE__)
#include <unistd.h>
#endif

#ifndef _WIN32
static void Resolve_File_Single(char * fname)
{
	Find_File_Data * ffblk;

	ffblk = Find_File_Data::CreateFindData();

	if (ffblk == nullptr) {
		return;
	}

	size_t name_len = strlen(fname);

	if (ffblk->FindFirst(fname) && name_len == strlen(ffblk->GetFullName())) {
		strncpy(fname, ffblk->GetFullName(), name_len + 1);
	}

	delete ffblk;
}
#endif

#if defined(__APPLE__)
// A missing folder is answered by its nearest existing parent, since no spelling of it exists either.
static bool Is_Case_Insensitive_Volume(char const * fname)
{
	std::string directory(fname);
	for (;;) {
		size_t const slash = directory.rfind('/');
		if (slash == std::string::npos) {
			return(pathconf(".", _PC_CASE_SENSITIVE) == 0);
		}
		directory.resize(slash);
		long const sensitive = pathconf(directory.empty() ? "/" : directory.c_str(), _PC_CASE_SENSITIVE);
		if (sensitive >= 0 || directory.empty()) {
			return(sensitive == 0);
		}
	}
}
#endif

void Resolve_File(char * fname)
{
#if defined(__APPLE__)
	// A case-insensitive volume opens the name as written or holds no other spelling of it.
	if (Is_Case_Insensitive_Volume(fname)) {
		return;
	}
#endif

#ifndef _WIN32
	// step through each sub-directory before going for the win
	char * next = fname;
	while (next = strchr(next, '/')) {
		*next = '\0';
		Resolve_File_Single(fname);
		*next++ = '/';
	}

	Resolve_File_Single(fname);
#endif
}

bool Find_First(const char * fname, unsigned int mode, Find_File_Data ** ffblk)
{
	if (ffblk == nullptr) {
		return false;
	}
	*ffblk = nullptr;

	*ffblk = Find_File_Data::CreateFindData();
	if ((*ffblk)->FindFirst(fname)) {
		return true;
	}

	delete *ffblk;
	*ffblk = nullptr;

	return false;
}

bool Find_Next(Find_File_Data * ffblk)
{
	if (ffblk == nullptr) {
		return false;
	}

	return ffblk->FindNext();
}

void Find_Close(Find_File_Data * ffblk)
{
	if (ffblk != nullptr) {
		delete ffblk;
	}
}
