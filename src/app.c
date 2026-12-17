/* Copyright (c) 2026 hors<horsicq@gmail.com>. SPDX-License-Identifier: MIT */
#include "app.h"

const xxfv_app cxmachoviewer_app = {
    "CXMachOViewer",
    "cxmachoviewer",
    CXMACHOVIEWER_VERSION,
    "Mach-O (macOS/iOS executable) viewer",
    "macho",
    "Pages: universal (fat) header and architectures, Mach header, load commands,\n"
    "segments and sections, libraries, dyld info (rebase/bind opcodes, export trie),\n"
    "symbol and string tables, dynamic symbol tables (indirect symbols, relocations),\n"
    "function starts, data in code, code signature, chained fixups, exceptions,\n"
    "overlay; and the generic pages (memory map, imports, exports, symbols, strings,\n"
    "entropy, hashes, hex, disassembly, structures). A universal file shows every\n"
    "architecture; the generic pages show its first Mach-O slice.\n"
    "A file that is not Mach-O opens with the generic pages."};
