/*
====================================================================================================

    lhaps2.c -- unpacks files from an LHA archive that lies in the main memory, method lh5 only

    guess: the decoder comes from LHa for UNIX (huf.c, maketbl.c and crcio.c there), which goes
    back to Haruhiko Okumura's ar002: the functions, their variables and nearly all statements are
    the same. The functions around it seem to be from a program for the first PlayStation:
    Lzhpsx_ptr, kkLHAPS2Init.

    A packed file is a row of blocks. Each block begins with three tables of code lengths, from
    which make_table builds the tables for decoding: c_table for letters and lengths of matches,
    pt_table first for the lengths in c_len, and then for the positions of matches.

====================================================================================================
*/
#include "common.h"

#define LZH_FILES 32                      // room for so many files of the archive. Nothing checks it

// guess: these, with the names that LHa for UNIX has for them
#define CHAR_BIT 8
#define UCHAR_MAX 255
#define THRESHOLD 3                       // the shortest match
#define MAXMATCH 256                      // the longest one
#define NC (UCHAR_MAX + MAXMATCH + 2 - THRESHOLD)    // codes for letters and lengths of matches: 510
#define CBIT 9                            // bits of the number of codes
#define NP 14                             // codes for positions: the number of bits of one
#define PBIT 4
#define NT 19                             // codes for the lengths of the other codes
#define TBIT 5

static int rd_lzhhdr(u_char *hdr_ptr, u_char *buf1st_ptr, LZH_EZ_HDR *hdr);
static void fillbuf(u_char n);
static void read_pt_len(short nn, short nbit, short i_special);
static void read_c_len(void);
static void make_table(short nchar, u_char *bitlen, short tablebits, u_short *table);
static int decode_lh5(u_char *buf_ptr, u_long original_size, u_long packed_size);

static u_char *get_ptr;                   // rd_lzhhdr, get_word and get_longword read here
static u_char *buf1st_ptr;                // the archive
static int Nfile;
static LZH_EZ_HDR *Lzhpsx_ptr;
static u_char *current_ptr;               // the packed data of the file that is being unpacked
static u_char *last_ptr;
static LZH_EZ_HDR header[LZH_FILES];

static u_short blocksize;                 // codes that are left in the block
static u_char subbitbuf;                  // the byte behind bitbuf, and how many bits of it are left
static u_char bitcount;
static u_short bitbuf;                    // the next 16 bits
static u_long compsize;                   // bytes that are left in the packed file

/*
================
kkLHAPS2Init

Makes a list of the archive's files. Returns how many there are.
================
*/
int kkLHAPS2Init(u_char *archive_addr)
{
    u_char *buf_ptr;
    int i;
    int nbyte;

    buf1st_ptr = current_ptr = archive_addr;

    buf_ptr = archive_addr;
    Nfile = 0;
    while ((nbyte = rd_lzhhdr(buf_ptr, archive_addr, NULL)) > 0) {
        buf_ptr += nbyte;
        Nfile++;
    }
    Lzhpsx_ptr = header;
    buf_ptr = archive_addr;
    i = 0;
    while ((nbyte = rd_lzhhdr(buf_ptr, archive_addr, &Lzhpsx_ptr[i])) > 0) {
        buf_ptr += nbyte;
        i++;
    }
    return Nfile;
}

/*
================
kkLHAPS2Decode

Unpacks the archive's file id. Returns -1 when there is none of that number.
================
*/
int kkLHAPS2Decode(int id, u_char *buf_ptr)
{
    if (id < 0 || id >= Nfile) {
        return -1;
    }
    current_ptr = buf1st_ptr + Lzhpsx_ptr[id].data_offset;
    last_ptr = current_ptr + Lzhpsx_ptr[id].packed_size;

    return decode_lh5(buf_ptr, Lzhpsx_ptr[id].original_size, Lzhpsx_ptr[id].packed_size);
}

/*
================
kkLHAPS2GetID

Returns the number of the file with this name, or -1.
================
*/
int kkLHAPS2GetID(char *name)
{
    int k;
    int m;
    int len;
    char *np;
    char *lzhnp;

    np = name;
    len = 0;
    while (*np) {
        np++;
        len++;
    }
    if (name == NULL || len <= 0) {
        return -1;
    }
    for (k = 0; k < Nfile; k++) {
        if (len == Lzhpsx_ptr[k].namelen) {
            lzhnp = (char *) Lzhpsx_ptr[k].name;
            np = name;
            for (m = len; m; m--, np++, lzhnp++) {
                if (*np != *lzhnp) {
                    break;
                }
            }
            if (m == 0) {
                return k;
            }
        }
    }
    return -1;
}

/*
================
get_word
================
*/
static short get_word(void)
{
    int b0;
    int b1;

    b0 = *get_ptr++;
    b1 = *get_ptr++;
    return b0 + (b1 << 8);
}

/*
================
get_longword
================
*/
static long get_longword(void)
{
    int b0;
    int b1;
    int b2;
    int b3;

    b0 = *get_ptr++;
    b1 = *get_ptr++;
    b2 = *get_ptr++;
    b3 = *get_ptr++;
    return b0 + (b1 << 8) + (b2 << 16) + (b3 << 24);
}

/*
================
rd_lzhhdr

Reads the head of a file in the archive, and puts what is needed of it into hdr, unless that is
NULL. Returns how many bytes the file has in the archive with its head, or 0 at the archive's end.
Only heads of level 1 and 2 are known.
================
*/
static int rd_lzhhdr(u_char *hdr_ptr, u_char *buf1st_ptr, LZH_EZ_HDR *hdr)
{
    LZH_HDR lzhhdr;
    int i;
    int delta;
    int hlen;

    get_ptr = hdr_ptr;
    lzhhdr.hdr_size = *get_ptr++;
    if (lzhhdr.hdr_size == 0) {
        return 0;
    }
    lzhhdr.hdr_sum = *get_ptr++;
    memcpy(lzhhdr.method, get_ptr, sizeof(lzhhdr.method));
    get_ptr += sizeof(lzhhdr.method);
    lzhhdr.skip_size = get_longword();
    lzhhdr.original_size = get_longword();
    get_ptr += 5;                         // the time, and an attribute
    lzhhdr.hdr_level = *get_ptr++;

    i = lzhhdr.hdr_level;
    switch (i) {
    case 1:
        lzhhdr.file_name_length = *get_ptr++;
        if (hdr) {
            hdr->namelen = lzhhdr.file_name_length;
            hdr->name = get_ptr;
        }
        get_ptr += lzhhdr.file_name_length;
        get_ptr += 3;                     // a checksum, and the system
        lzhhdr.extend_hdr_size = 0;
        while ((hlen = get_word()) > 0) {    // further parts of the head, each with the length of the next one
            get_ptr += hlen - 2;
        }
        delta = 2;
        break;

    case 2:
        get_ptr += 3;
        while ((hlen = get_word()) > 0) {
            u_char type;                  // our name

            type = *get_ptr++;
            switch (type) {
            case 1:                       // the file's name
                hlen -= 3;
                lzhhdr.file_name_length = hlen;
                if (hdr) {
                    hdr->name = get_ptr;
                    hdr->namelen = lzhhdr.file_name_length;
                }
                get_ptr += hlen;
                break;
            case 0:                       // a checksum of the head
                get_ptr += 2;
                break;
            case 2:                       // the name of its folder
            default:
                hlen -= 3;
                get_ptr += hlen;
                break;
            }
        }
        lzhhdr.extend_hdr_size = 0;
        delta = 0;
        break;

    default:
        return 0;
    }

    if (hdr) {
        hdr->data_offset = get_ptr - buf1st_ptr;
        hdr->original_size = lzhhdr.original_size;
        hdr->packed_size = lzhhdr.skip_size - lzhhdr.extend_hdr_size;
    }
    return lzhhdr.skip_size + lzhhdr.hdr_size + delta;
}

/*
================
getbits

Returns the next n bits.
================
*/
static u_short getbits(u_char n)
{
    u_short x;                            // our name

    x = bitbuf >> (2 * CHAR_BIT - n);
    fillbuf(n);
    return x;
}

/*
================
fillbuf

Shifts bitbuf by n bits and reads n new ones into it.
================
*/
static void fillbuf(u_char n)
{
    u_char sbb;
    u_char bc;
    u_short bb;
    u_long cs;

    sbb = subbitbuf;
    bc = bitcount;
    bb = bitbuf;
    cs = compsize;

    while (n > bc) {
        n -= bc;
        bb = (bb << bc) + (sbb >> (CHAR_BIT - bc));
        if (cs != 0) {
            cs--;
            sbb = current_ptr == last_ptr ? 0xFF : *current_ptr++;
        } else {
            sbb = 0;
        }
        bc = CHAR_BIT;
    }
    bitbuf = (bb << n) + (sbb >> (CHAR_BIT - n));
    subbitbuf = sbb << n;
    bitcount = bc - n;
    compsize = cs;
}

// All tables are in the scratchpad. Those of make_table follow at 0x70003480
static u_short *left = (u_short *) 0x70000000;       // the branches of the trees for codes that are too long for the tables
static u_short *right = (u_short *) 0x70000800;
static u_char *c_len = (u_char *) 0x70001000;
static u_char *pt_len = (u_char *) 0x70001200;
static u_short *c_table = (u_short *) 0x70001280;
static u_short *pt_table = (u_short *) 0x70003280;

/*
================
decode_c_st1

Returns the next letter, or 256 and more for the length of a match.
================
*/
static u_short decode_c_st1(void)
{
    u_short j;
    u_short mask;

    if (blocksize == 0) {
        blocksize = getbits(16);
        read_pt_len(NT, TBIT, 3);
        read_c_len();
        read_pt_len(NP, PBIT, -1);
    }
    blocksize--;
    j = c_table[bitbuf >> 4];
    if (j < NC) {
        fillbuf(c_len[j]);
    } else {
        fillbuf(12);
        mask = 1 << (16 - 1);
        do {
            if (bitbuf & mask) {
                j = right[j];
            } else {
                j = left[j];
            }
            mask >>= 1;
        } while (j >= NC);
        fillbuf(c_len[j] - 12);
    }
    return j;
}

/*
================
decode_p_st1

Returns how far back the match is, less 1.
================
*/
static u_short decode_p_st1(void)
{
    u_short j;
    u_short mask;

    j = pt_table[bitbuf >> (16 - 8)];
    if (j < NP) {
        fillbuf(pt_len[j]);
    } else {
        fillbuf(8);
        mask = 1 << (16 - 1);
        do {
            if (bitbuf & mask) {
                j = right[j];
            } else {
                j = left[j];
            }
            mask >>= 1;
        } while (j >= NP);
        fillbuf(pt_len[j] - 8);
    }
    if (j != 0) {
        j = (1 << (j - 1)) + getbits(j - 1);
    }
    return j;
}

/*
================
read_pt_len

Reads the lengths of nn codes into pt_len and makes pt_table of them. nbit are the bits of their
number. Behind the first i_special codes a number of codes that aren't used can be left out.
================
*/
static void read_pt_len(short nn, short nbit, short i_special)
{
    short i;
    short c;
    short n;
    u_short mask;

    n = getbits(nbit);
    if (n == 0) {
        c = getbits(nbit);
        for (i = 0; i < nn; i++) {
            pt_len[i] = 0;
        }
        for (i = 0; i < 256; i++) {
            pt_table[i] = c;
        }
    } else {
        i = 0;
        while (i < n) {
            c = bitbuf >> (16 - 3);
            if (c == 7) {
                mask = 1 << (16 - 4);
                while (mask & bitbuf) {
                    mask >>= 1;
                    c++;
                }
            }
            fillbuf((c < 7) ? 3 : c - 3);
            pt_len[i++] = c;
            if (i == i_special) {
                c = getbits(2);
                while (--c >= 0) {
                    pt_len[i++] = 0;
                }
            }
        }
        while (i < nn) {
            pt_len[i++] = 0;
        }
        make_table(nn, pt_len, 8, pt_table);
    }
}

/*
================
read_c_len

Reads the lengths of the codes for letters and matches into c_len and makes c_table of them.
================
*/
static void read_c_len(void)
{
    short i;
    short c;
    short n;

    n = getbits(CBIT);
    if (n == 0) {
        c = getbits(CBIT);
        for (i = 0; i < NC; i++) {
            c_len[i] = 0;
        }
        for (i = 0; i < 4096; i++) {
            c_table[i] = c;
        }
    } else {
        i = 0;
        while (i < n) {
            c = pt_table[bitbuf >> (16 - 8)];
            if (c >= NT) {
                u_short mask;

                mask = 1 << (16 - 9);
                do {
                    if (bitbuf & mask) {
                        c = right[c];
                    } else {
                        c = left[c];
                    }
                    mask >>= 1;
                } while (c >= NT);
            }
            fillbuf(pt_len[c]);
            if (c <= 2) {                 // a number of codes that aren't used
                if (c == 0) {
                    c = 1;
                } else if (c == 1) {
                    c = getbits(4) + 3;
                } else {
                    c = getbits(CBIT) + 20;
                }
                while (--c >= 0) {
                    c_len[i++] = 0;
                }
            } else {
                c_len[i++] = c - 2;
            }
        }
        while (i < NC) {
            c_len[i++] = 0;
        }
        make_table(NC, c_len, 12, c_table);
    }
}

/*
================
make_table

Makes the table for decoding nchar codes from their lengths. A code of up to tablebits bits is in
the table itself. For a longer one the table has the root of a tree in left and right.
================
*/
static void make_table(short nchar, u_char *bitlen, short tablebits, u_short *table)
{
    u_short *count = (u_short *) 0x70003480;     // how many codes have a length
    u_short *weight = (u_short *) 0x700034C0;    // 0x10000 >> length
    u_short *start = (u_short *) 0x70003500;     // the first code of a length
    u_short total;
    u_int i;
    int j;
    int k;
    int l;
    int m;
    int n;
    int avail;
    u_short *p;

    avail = nchar;

    for (i = 1; i <= 16; i++) {
        count[i] = 0;
        weight[i] = 1 << (16 - i);
    }
    for (i = 0; i < nchar; i++) {
        count[bitlen[i]]++;
    }

    total = 0;
    for (i = 1; i <= 16; i++) {
        start[i] = total;
        total += weight[i] * count[i];
    }

    m = 16 - tablebits;
    for (i = 1; i <= tablebits; i++) {
        start[i] >>= m;
        weight[i] >>= m;
    }

    j = start[tablebits + 1] >> m;
    k = 1 << tablebits;
    if (j != 0) {
        for (i = j; i < k; i++) {
            table[i] = 0;
        }
    }

    for (j = 0; j < nchar; j++) {
        k = bitlen[j];
        if (k == 0) {
            continue;
        }
        l = start[k] + weight[k];
        if (k <= tablebits) {
            for (i = start[k]; i < l; i++) {
                table[i] = j;
            }
        } else {
            i = start[k];
            p = &table[i >> m];
            i <<= tablebits;
            n = k - tablebits;
            while (--n >= 0) {
                if (*p == 0) {
                    right[avail] = left[avail] = 0;
                    *p = avail++;
                }
                if (i & 0x8000) {
                    p = &right[*p];
                } else {
                    p = &left[*p];
                }
                i <<= 1;
            }
            *p = j;
        }
        start[k] = l;
    }
}

/*
================
decode_lh5
================
*/
static int decode_lh5(u_char *buf_ptr, u_long original_size, u_long packed_size)
{
    int i;
    int j;
    int k;
    int c;
    int org_size;
    int count;

    org_size = original_size;
    compsize = packed_size;

    blocksize = bitbuf = subbitbuf = bitcount = 0;
    fillbuf(2 * CHAR_BIT);

    for (count = 0; count < org_size;) {
        c = decode_c_st1();
        if (c <= UCHAR_MAX) {
            *buf_ptr = c;
            count++;
            buf_ptr++;
        } else {
            j = c - (UCHAR_MAX + 1 - THRESHOLD);
            i = decode_p_st1() + 1;
            for (k = 0; k < j; k++) {
                if (count + k - i >= 0) {
                    *buf_ptr = buf_ptr[-i];
                } else {
                    *buf_ptr = ' ';
                }
                buf_ptr++;
            }
            count += j;
        }
    }
    return 0;
}
