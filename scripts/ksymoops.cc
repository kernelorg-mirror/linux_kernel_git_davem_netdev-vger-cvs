// ksymoops.cc v1.7 -- A simple filter to resolve symbols in Linux Oops-logs
// Copyright (C) 1995 Greg McGary <gkm@magilla.cichlid.com>
// compile like so: g++ -o ksymoops ksymoops.cc -liostream

// Update to binutils 2.8 and handling of header text on oops lines by
// Keith Owens <kaos@ocs.com.au>

//////////////////////////////////////////////////////////////////////////////

// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2, or (at your option)
// any later version.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License
// along with this program; see the file COPYING.  If not, write to the
// Free Software Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

// This is a simple filter to resolve EIP and call-trace symbols from
// a Linux kernel "Oops" log.  Supply the symbol-map file name as a
// command-line argument, and redirect the oops-log into stdin.  Out
// will come the EIP and call-trace in symbolic form.

// Changed by Andreas Schwab <schwab@issan.informatik.uni-dortmund.de>
// adapted to Linux/m68k

// Sparc and Sparc64 support Jakub Jelinek <jj@ultra.linux.cz>
// For sparc64, compile with: g++ -DARCH_sparc64 -o ksymoops ksymoops.cc -lstdc++
// For sparc, just with: g++ -o ksymoops ksymoops.cc -lstdc++

//////////////////////////////////////////////////////////////////////////////

// BUGS:
// * Only resolves operands of jump and call instructions.

#include <fstream.h>
#include <strstream.h>
#include <iomanip.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <a.out.h>

inline int strnequ(char const* x, char const* y, size_t n) { return (strncmp(x, y, n) == 0); }

#ifdef __sparc__
const int code_size = 36;
#else
const int code_size = 20;
#endif

//////////////////////////////////////////////////////////////////////////////

class KSym
{
    friend class NameList;

  private:
    unsigned long address_;
    char* name_;
    long offset_;
    long extent_;

  private:
    istream& scan(istream&);
    ostream& print(ostream&) const;
    void set_extent(KSym const& next_ksym) { extent_ = next_ksym.address_ - address_; }

  public:
    friend istream& operator >> (istream& is, KSym& k) { return k.scan(is); }
    friend ostream& operator << (ostream& os, const KSym& k) { return k.print(os); }
};

istream&
KSym::scan(istream& is)
{
    is >> ::hex >> address_;
    char type;
    is >> type;
    char name[128];
    is >> name;
    name_ = new char [strlen(name)+1];
    strcpy(name_, name);
    offset_ = 0;
    return is;
}

ostream&
KSym::print(ostream& os) const
{
#ifndef __sparc__
    os << ::hex << address_ + offset_ << ' ' << '<' << name_;
#else
    os << " (" << name_;
#endif
    if (offset_)
	os << '+' << ::hex << offset_ << '/' << ::hex << extent_;
#ifndef __sparc__
    return os << '>';
#else
    return os << ')';
#endif
}

//////////////////////////////////////////////////////////////////////////////

class NameList
{
  private:
    // Caution: Fixed Allocation!
    // This should suffice for awhile since 1.1.86 has only 2482 symbols.
    // Ok, does not suffice any more...
    KSym ksyms_0_[16000];
    int cardinality_;

  public:
    NameList() : cardinality_(0) { }
    
  private:
    istream& scan(istream&);

  public:
    int valid() { return (cardinality_ > 0); }
	
    KSym* find(unsigned long address);
    void decode(unsigned char* code, long eip_addr);
    
  public:
    friend istream& operator >> (istream& is, NameList& n) { return n.scan(is); }
};

KSym*
NameList::find(unsigned long address)
{
    if (!valid())
	return 0;
    KSym* start = ksyms_0_;
    KSym* end = &ksyms_0_[cardinality_ - 1];
    if (address < start->address_ || address >= end->address_)
	return 0;

    KSym* mid;
    while (start <= end) {
	mid = &start[(end - start) / 2];
	if (mid->address_ < address)
	    start = mid + 1;
	else if (mid->address_ > address)
	    end = mid - 1;
	else
	    return mid;
    }
    while (mid->address_ > address)
	--mid;
    mid->offset_ = address - mid->address_;
    if (mid->offset_ > mid->extent_)
	clog << "Oops! " << *mid << endl;
    return mid;
}

void
NameList::decode(unsigned char* code, long eip_addr)
{
    /* This is a hack to avoid using gcc.  We create an object file by
       concatenating objfile_head, the twenty bytes of code, and
       objfile_tail.  */
#ifdef __sparc__
    unsigned int objfile_head[8] = {
	0x01030107, code_size, 0, 0, sizeof (struct nlist) * 3, 0, 0, 0
#else
    static struct exec objfile_head = {
	OMAGIC, code_size + 4, 0, 0, sizeof (struct nlist) * 3, 0, 0, 0
#endif
    };
    static struct {
#ifndef __sparc__
	unsigned char tail[4];
#endif
	struct nlist syms[3];
	unsigned long strsize;
	char strings[42];
    } objfile_tail = {
#ifdef i386
	{ 0x00, 0x90, 0x90, 0x90 },
#endif
#if defined(mc68000)
	{ 0x00, 0x00, 0x00, 0x00 },
#endif
	{ { (char *) 4, N_TEXT, 0, 0, 0 },
	  { (char *) 19, N_TEXT, 0, 0, 0 },
	  { (char *) 37, N_TEXT | N_EXT, 0, 0, 0 } },
	42,
	"gcc2_compiled.\0___gnu_compiled_c\0_EIP\0"
    };
#if defined(__sparc__) && (defined(ARCH_sparc64) || defined(__sparc_v9__))
    char const* objdump_command = "objdump -d -m sparc:v9a oops_decode.o";
    char const* objfile_name = &objdump_command[24];
#else
    char const* objdump_command = "objdump -d oops_decode.o";
    char const* objfile_name = &objdump_command[11];
#endif
    ofstream objfile_stream(objfile_name);

    objfile_stream.write((char *) &objfile_head, sizeof(objfile_head));
    objfile_stream.write(code, code_size);
    objfile_stream.write((char *) &objfile_tail, sizeof(objfile_tail));
    objfile_stream.close();
    
    FILE* objdump_FILE = popen(objdump_command, "r");
    if (objdump_FILE == 0) {
	clog << "Sorry, without " << objdump_command << ", I can't disassemble the `Code' section." << endl;
	return;
    }
    
    char buf[1024];
    int lines = 0;
    int eip_seen = 0;
    long offset;
    while (fgets(buf, sizeof(buf), objdump_FILE)) {
	if (strlen(buf) < 14)
	    continue;
	if (eip_seen && buf[4] == ':') {
	    // assume objdump from binutils 2.8..., reformat to old style
	    offset = strtol(buf, 0, 16);
	    char newbuf[sizeof(buf)];
	    memset(newbuf, '\0', sizeof(newbuf));
	    ostrstream ost(newbuf, sizeof(newbuf));
	    ost.width(8);
	    ost << hex << offset;
	    ost << " <_EIP+" << hex << offset << ">: " << &buf[6] << ends;
	    strcpy(buf, newbuf);
	}
	if (!strnequ(&buf[9], "<_EIP", 5) && !strnequ(&buf[17], "<_EIP", 5))
	    continue;
#ifdef __sparc__
	if (!eip_seen) {
		eip_seen = 1;
		continue;
	}
#else
	eip_seen = 1;
#endif
	if (strstr(buf, " is out of bounds"))
	    break;
	lines++;
	cout << "Code: ";
	if (!valid()) {
	    cout << buf;
	    continue;
	}
	offset = strtol(buf, 0, 16);
	char* bp_0 = strchr(buf, '>');
	KSym* ksym = find(eip_addr + offset);
	if (bp_0)
	    bp_0 += 2;
	else
	    bp_0 = strchr(buf, ':');
#ifdef __sparc__
	cout << hex << eip_addr + offset;
#endif
	if (ksym)
	    cout << *ksym << ' ';
	char *bp_1 = strstr(bp_0, "\t");        // objdump from binutils 2.8...
	if (bp_1) {
	    ++bp_1;
#ifdef __sparc__
	    char *bp_2 = strstr(bp_1, "\t");
	    int i;
	    if (bp_2 && bp_2 - bp_1 == 13) {
		for (i = 0; i < 4; i++) {
		    if (!isxdigit(bp_1[3*i]) || !isxdigit(bp_1[3*i+1]) || bp_1[3*i+2] != ' ')
			break;
		}
		if (i == 4)
		    bp_1 = bp_2 + 1;
	    }
#endif
	} else
	    bp_1 = bp_0;
	char *bp = bp_1;
	while (!isspace(*bp))
	    bp++;
	while (isspace(*bp))
	    bp++;
#ifdef i386
	if (!isxdigit(*bp)) {
	    cout << bp_0;
	} else if (*bp_1 == 'j' || strnequ(bp_1, "call", 4)) { // a jump or call insn
	    long rel_addr = strtol(bp, 0, 16);
	    ksym = find(eip_addr + rel_addr);
	    if (ksym) {
		*bp++ = '\0';
		cout << bp_0 << *ksym << endl;
	    } else
		cout << bp_0;
#endif
#ifdef mc68000
	if (!isxdigit(*bp)) {
	    cout << bp_0;
	} else if ((bp_1[0] == 'b' && bp_1[4] == ' ' && strchr("swl", bp_1[3]))
		   || (bp_1[0] == 'd' && bp_1[1] == 'b')) {
	    // a branch or decr-and-branch insn
	    if (bp_1[0] == 'd') // skip register
		while (*bp && *bp++ != ',');
	    long rel_addr = strtoul(bp, 0, 16);
	    ksym = find(eip_addr + rel_addr);
	    if (ksym) {
		*bp++ = '\0';
		cout << bp_0 << *ksym << endl;
	    } else
	      cout << bp_0;
#endif
#ifdef __sparc__
	if (*bp_1 == 'b' || strnequ(bp_1, "call", 4)) { // a jump or call insn
	    if (bp_1[0] == 'b') {
		while (!isspace(*bp))
		    bp++;
		while (isspace(*bp))
		    bp++;
	    }
	    long rel_addr = strtoul(bp, 0, 16);
	    ksym = find(eip_addr + rel_addr);
	    if (ksym) {
		*bp++ = '\0';
		cout << bp_0 << hex << eip_addr + rel_addr << *ksym << endl;
	    } else {
		*bp++ = '\0';
		cout << bp_0 << hex << eip_addr + rel_addr << endl;
	    }
#endif
	} else {
#ifdef __sparc__
	    char *p = strchr(bp_0, '!');
	    if (p && p[1] == ' ' && isxdigit(p[2])) {
		long abs_addr = strtoul(p + 2, 0, 16);
		ksym = find(abs_addr);
		if (ksym) {
		    p[2] = 0;
		    cout << bp_0 << hex << abs_addr << *ksym << endl;
		    continue;
		}
	    }
#endif
	    cout << bp_0;
	}
    }
    if (!lines)
	clog << "Sorry, your " << objdump_command << " can't disassemble--you must upgrade your binutils." << endl;
    pclose(objdump_FILE);
    unlink(objfile_name);
}

istream&
NameList::scan(istream& is)
{
    KSym* ksyms = ksyms_0_;
    int cardinality = 0;
    while (!is.eof()) {
	is >> *ksyms;
#ifdef __sparc__
	if (!cardinality && strcmp(ksyms->name_, "start"))
	    continue;
#endif
	if (cardinality++ > 0)
	    ksyms[-1].set_extent(*ksyms);
	ksyms++;
    }
    cardinality_ = --cardinality;
    return is;
}

//////////////////////////////////////////////////////////////////////////////

char const* program_name;

void
usage()
{
    clog << "Usage: " << program_name << " [ System.map ] < oops-log" << endl;
    exit(1);
}

int
main(int argc, char** argv)
{
    char c;
    char *oops_column = NULL;
    program_name = (argc--, *argv++);

    NameList names;
    if (argc > 1)
	usage();
    else if (argc == 1) {
	char const* map_file_name = (argc--, *argv++);
	ifstream map(map_file_name);
	if (map.bad())
	    clog << program_name << ": Can't open `" << map_file_name << "'" << endl;
	else {
	    map >> names;
	    cout << "Using `" << map_file_name << "' to map addresses to symbols." << endl;
	}
    }
    if (!names.valid())
	cout << "No symbol map.  I'll only show you disassembled code." << endl;
    cout << endl;

    char buffer[1024];
    while (1) {
	long eip_addr;
	cin.get(buffer, sizeof(buffer));
	if (cin.eof())
	    break;
	cin.get(c);	/* swallow newline */
#ifdef i386
	if (strstr(buffer, "EIP:") && names.valid()) {
	    oops_column =  strstr(buffer, "EIP:");
	    if (sscanf(oops_column+13, "[<%x>]", &eip_addr) != 1) {
	    	cout << "Cannot read eip address from EIP: line.  Is this a valid oops file?" << endl;
		exit(1);
	    }
	    cout << ">>EIP: ";
	    KSym* ksym = names.find(eip_addr);
	    if (ksym)
		cout << *ksym << endl;
	    else
		cout << ::hex << eip_addr << " cannot be resolved" << endl;
	}
#endif
#ifdef mc68000
	if (strstr(buffer, "PC:") && names.valid()) {
	    oops_column =  strstr(buffer, "PC:");
	    if (sscanf(oops_column+4, "[<%x>]", &eip_addr) != 1) {
	    	cout << "Cannot read pc address from PC: line.  Is this a valid oops file?" << endl;
		exit(1);
	    }
	    cout << ">>PC: ";
	    KSym* ksym = names.find(eip_addr);
	    if (ksym)
		cout << *ksym << endl;
	    else
		cout << ::hex << eip_addr << " cannot be resolved" << endl;
	}
#endif
#ifdef __sparc__
	static struct sparc_tests {
        	char *str;
		int len;
	} tests[] = { { "PC: ", 4 },
		{ " o7: ", 5 },
		{ " ret_pc: ", 9 },
		{ " i7: ", 5 },
		{ "Caller[", 7 },
		{ "g0: ", 4 },
#if defined(ARCH_sparc64) || defined(__sparc_v9__)
		{ "g4: ", 4 },
		{ "o0: ", 4 },
#endif
		{ "l0: ", 4 },
#if defined(ARCH_sparc64) || defined(__sparc_v9__)
		{ "l4: ", 4 },
		{ "i0: ", 4 },
#endif
		{ 0, 0 },
	};
	int i, j, ndigits;
	char *kp, *kp2;
	long value;
	for (i = 0; i < 11 && tests[i].str; i++) {
		kp = strstr(buffer, tests[i].str);
		if (!kp) continue;
		if (i < 5) {
			kp2 = kp + tests[i].len;
			if (!isxdigit(*kp2)) continue;
			for (ndigits = 1; isxdigit(kp2[ndigits]); ndigits++);
			if (ndigits != 8 && ndigits != 16) continue;
			/* On sparc64, all kernel addresses are in first 4GB */
			if (ndigits == 16) {
				if (strncmp (kp2, "00000000", 8)) continue;
				kp2 += 8;
			}
		}
		if (!i) {
			char *kp3, *kp4, c;
#if defined(ARCH_sparc64) || defined(__sparc_v9__)
			kp4 = strstr(buffer, "TSTATE: ");

			unsigned int asi, pil, cwp;
			for (c = 8; c < 24; c++)
				if (!isxdigit(kp4[(int)c]))
					break;
			if (c != 24) continue;
			c = kp4[16];
			kp4[16] = 0;
			value = strtoul(kp4 + 8, NULL, 16);
			kp4[16] = c;
			cout << "XCC: " << hex << ((value >> 4) & 0xf);
			cout << " ICC: " << hex << (value & 0xf);
			value = strtoul(kp4 + 16, NULL, 16);
			cout << " ASI: " << hex << ((value >> 24) & 0xff);
			cout << " PIL: " << hex << ((value >> 20) & 0xf);
			cout << " CWP: " << hex << (value & 0x1f);
			cout << " MM: ";
			if (value & 0x4000) cout << "PSO";
			else if (value & 0x8000) cout << "RMO";
			else cout << "TSO";
			value &= ~0xc000;
			cout << " PSTATE: ";
			int comma = 0;
			if (value & 0x100) { if (comma) cout << ","; cout << "AG"; comma = 1; }
			if (value & 0x200) { if (comma) cout << ","; cout << "IE"; comma = 1; }
			if (value & 0x400) { if (comma) cout << ","; cout << "PRIV"; comma = 1; }
			if (value & 0x800) { if (comma) cout << ","; cout << "AM"; comma = 1; }
			if (value & 0x1000) { if (comma) cout << ","; cout << "PEF"; comma = 1; }
			if (value & 0x2000) { if (comma) cout << ","; cout << "RED"; comma = 1; }
			if (value & 0x10000) { if (comma) cout << ","; cout << "TLE"; comma = 1; }
			if (value & 0x20000) { if (comma) cout << ","; cout << "CLE"; comma = 1; }
			if (value & 0x40000) { if (comma) cout << ","; cout << "MG"; comma = 1; }
			if (value & 0x80000) { if (comma) cout << ","; cout << "IG"; comma = 1; }
			cout << endl;
#else
			kp4 = strstr(buffer, "PSR:");
#endif
			oops_column = kp4;
			if (!kp4) continue;
			if (ndigits == 16 && kp > buffer && kp[-1L] != 'T') continue;
			kp3 = kp2 + 8;
			if (ndigits == 16) {
				if (strncmp (kp3, " TNPC: 00000000", 15) || !isxdigit(kp3[15]))
					continue;
				kp3 += 15;
			} else {
				if (strncmp (kp3, " NPC: ", 6) || !isxdigit(kp3[6]))
					continue;
				kp3 += 6;
			}
			for (j = 0; isxdigit(kp3[j]); j++);
			if (j != 8) continue;
			eip_addr = strtoul(kp2, (char **) 0, 16);
			kp2[8] = 0;
			cout << kp4;
			kp2[8] = ' ';
			KSym* ksym1 = names.find(eip_addr);
			if (ksym1)
				cout << *ksym1;
			value = strtoul(kp3, (char **) 0, 16);
			c = kp3[8];
			kp3[8] = 0;
			cout << kp2+8;
			kp3[8] = c;
			if (value != eip_addr + 4) {
				KSym *ksym2 = names.find(value);
				if (ksym2)
					cout << *ksym2;
			}
			cout << kp3+8 << endl;
		} else if (i < 5) {
			char *kp4;

#if defined(ARCH_sparc64) || defined(__sparc_v9__)
#define OIREG	"4"
#else
#define OIREG	"0"
#endif
			if (i <= 2)
				kp4 = strstr(buffer, "o" OIREG ": ");
			else if (i == 3)
				kp4 = strstr(buffer, "i" OIREG ": ");
			else
				kp4 = kp;
			if (!kp4)
				continue;
			c = kp2[8];
			kp2[8] = 0;
			cout << kp4;
			kp2[8] = c;
			value = strtoul(kp2, (char **) 0, 16);
			KSym* ksym = names.find(value);
			if (ksym)
				cout << *ksym;
			cout << kp2+8 << endl;
		} else {
			cout << kp << endl;
		}
	}
#else
	else if (oops_column && strstr(oops_column, "[<") && names.valid()) {
	    unsigned long address;
	    while (strstr(oops_column, "[<")) {
		char *p = oops_column;
		while (1) {
		    while (*p && *p++ != '[')
			;
		    if (sscanf(p, "<%x>]", &address) != 1)
			break;
		    cout << "Trace: ";
		    KSym* ksym = names.find(address);
		    if (ksym)
			cout << *ksym;
		    else
			cout << ::hex << address;
		    cout << endl;
		}
		cin.get(buffer, sizeof(buffer));
		if (cin.eof())
		    break;
		cin.get(c);	/* swallow newline */
	    }
	}
#endif

#ifndef __sparc__
	if (oops_column && strnequ(oops_column, "Code:", 5)) {
	    unsigned char code[code_size];
	    unsigned char* cp = code;
	    unsigned char* end = &code[code_size];
	    char *p = oops_column + 5;
	    int c;
	    memset(code, '\0', sizeof(code));
	    while (*p && cp < end) {
	    	while (*p == ' ')
		    ++p;
		if (sscanf(p, "%x", &c) != 1)
		    break;
#ifdef mc68000
		*cp++ = c >> 8;
#endif
		*cp++ = c;
	    	while (*p && *p++ != ' ')
		    ;
	    }
	    names.decode(code, eip_addr);
	}
#else
	if (oops_column && strnequ(oops_column, "Instruction DUMP:", 17)) {
	    unsigned int code[code_size/sizeof(unsigned int)];
	    memset(code, '\0', sizeof(code));
	    char *p = oops_column + 17;
	    int insn = 0;
	    unsigned int c;
	    while (*p && insn < 9) {
	    	while (*p == ' ')
		    ++p;
		if (insn == 3 && *p == '<') ++p;
		if (sscanf(p, "%x", &c) != 1)
		    break;
		code[insn++] = c;
		while (*p && *p++ != ' ')
		    ;
	    }
	    names.decode((unsigned char *)code, eip_addr - 12);
	}
#endif
    }
    cout << flush;

    return 0;
}
