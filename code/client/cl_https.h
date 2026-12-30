/*
===========================================================================
Copyright (C) 2026 the OpenMoHAA team

This file is part of OpenMoHAA source code.

OpenMoHAA source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

OpenMoHAA source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OpenMoHAA source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
#pragma once

#include <string>

// Requests to the account service. They run on their own thread, one at a time,
// so that a slow network never stops a frame.

struct httpsReply_t {
    int         status; // 0 when there was no answer
    std::string body;
};

// Only https, or http to this same computer for the tests. Without a path
bool Https_ValidOrigin(const std::string& origin);
// An empty token or body is left out. A body makes it a POST. False if another one is running
bool Https_Start(const std::string& origin, const char *path, const std::string& token, const std::string& body);
bool Https_Busy(void);
// True once, when the answer is there
bool Https_Take(httpsReply_t& reply);
// Forgets the request that is running
void Https_Cancel(void);

// Encrypts for this user of the computer. Empty when it is not possible
std::string Https_Protect(const std::string& text);
std::string Https_Unprotect(const std::string& data);
