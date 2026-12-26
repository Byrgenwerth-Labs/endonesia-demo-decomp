/*
====================================================================================================

    deci2drv.c -- a link to a program on the development computer that shows the feelings (KJ)

    That program asks for values, tables or flags with a KJP_HDR, and the answer has the same head with
    the next number as its code. The data travel through Sony's DECI2, whose events come as interrupts.
    InitDeci2drv would open the link, but does nothing in this version, so none of this is ever used.

====================================================================================================
*/
#include "common.h"

static void BranchTypeRead(int result);
static void SendInfo(int result);
static void SendData(int result);
static void SendFlag(int result);

#define KJ_PROTO 0xE001           // DECI2's number for this link: guess, one of those for the user
#define KJ_KAZU 22                // feelings

#define KJP_GET_DATA 2            // KJP_HDR.code
#define KJP_DATA 3
#define KJP_GET_INFO 4
#define KJP_INFO 5
#define KJP_GET_FLAG 6
#define KJP_FLAG 7

static volatile OPT opt;          // volatile: DECI2 calls EventHandler in interrupts, and that changes it
static char wbuf[65536];
static char rbuf[65536];

/*
================
EventHandler

DECI2 calls it for each event, with its number of bytes in param. rbytes -1 stands for an error until the
whole message is there.
================
*/
static void EventHandler(int event, int param, volatile OPT *opt)
{
    int n;

    switch (event) {
    case DECI2_READ:
        if (opt->rlen + param > sizeof(rbuf)) {
            opt->rbytes = -1;
            break;
        }
        n = sceDeci2ExRecv(opt->s, opt->rptr + opt->rlen, param);
        if (n < 0) {
            opt->rbytes = -1;
            break;
        }
        opt->rlen += n;
        break;

    case DECI2_READDONE:
        if (opt->rbytes == -1) {
            opt->rbytes = opt->rlen;
            opt->rlen = 0;
            BranchTypeRead(1);
        } else {
            opt->rbytes = opt->rlen;
            opt->rlen = 0;
            BranchTypeRead(0);
        }
        break;

    case DECI2_WRITE:
        n = sceDeci2ExSend(opt->s, opt->wptr, opt->wlen);
        if (n < 0) {
            opt->rbytes = -1;
            break;
        }
        opt->wptr += n;
        opt->wlen -= n;
        break;

    case DECI2_WRITEDONE:
        if (opt->wlen != 0) {
            opt->rbytes = -1;
        }
        opt->wptr = (u_char *) ((u_int) wbuf | 0x20000000);    // past the cache
        break;

    case DECI2_CHSTATUS:
        break;

    case DECI2_ERROR:
        break;

    default:
        break;
    }
}

/*
================
BranchTypeRead

Answers the message in the read buffer. result is 1 if there was an error while it came.
================
*/
static void BranchTypeRead(int result)
{
    sceDeci2Hdr *hdr;
    KJP_HDR *kjp_hd;

    hdr = (sceDeci2Hdr *) opt.rptr;
    kjp_hd = (KJP_HDR *) (hdr + 1);
    switch (kjp_hd->code) {
    case KJP_GET_DATA:
        SendData(result);
        break;
    case KJP_GET_INFO:
        SendInfo(result);
        break;
    case KJP_GET_FLAG:
        SendFlag(result);
        break;
    default:
        break;
    }
}

/*
================
SendInfo

The borders and other fixed values of each feeling.
================
*/
static void SendInfo(int result)
{
    int i;
    sceDeci2Hdr *d2_hdr = (sceDeci2Hdr *) opt.wptr;
    KJP_HDR *kjp_hdr = (KJP_HDR *) (d2_hdr + 1);
    INFO_DATA_LIST *dt = (INFO_DATA_LIST *) (kjp_hdr + 1);

    opt.wlen = sizeof(sceDeci2Hdr) + sizeof(KJP_HDR) + sizeof(INFO_DATA_LIST);

    d2_hdr->len = opt.wlen;
    d2_hdr->rsvd = 0;
    d2_hdr->proto = KJ_PROTO;
    d2_hdr->src = 'E';
    d2_hdr->dest = 'H';

    kjp_hdr->code = KJP_INFO;
    kjp_hdr->result = result;

    for (i = 0; i < KJ_KAZU; i++) {
        KJ_GetInfo(i, &dt->info[i]);
    }
    sceDeci2ExReqSend(opt.s, d2_hdr->dest);
}

/*
================
SendData

The present value of each feeling, and its kandoj and kandok (guess: how strongly it reacts).
================
*/
static void SendData(int result)
{
    int i;
    sceDeci2Hdr *d2_hdr = (sceDeci2Hdr *) opt.wptr;
    KJP_HDR *kjp_hdr = (KJP_HDR *) (d2_hdr + 1);
    VALUE_DATA *v_data = (VALUE_DATA *) (kjp_hdr + 1);

    opt.wlen = sizeof(sceDeci2Hdr) + sizeof(KJP_HDR) + sizeof(VALUE_DATA);

    d2_hdr->len = opt.wlen;
    d2_hdr->rsvd = 0;
    d2_hdr->proto = KJ_PROTO;
    d2_hdr->src = 'E';
    d2_hdr->dest = 'H';

    kjp_hdr->code = KJP_DATA;
    kjp_hdr->result = result;

    for (i = 0; i < KJ_KAZU; i++) {
        v_data->value[i] = *opt.KJ_Value[i];
        v_data->kandoj[i] = *opt.KJ_KandoJ[i];
        v_data->kandok[i] = *opt.KJ_KandoK[i];
    }
    sceDeci2ExReqSend(opt.s, d2_hdr->dest);
}

/*
================
SendFlag
================
*/
static void SendFlag(int result)
{
    int i;
    sceDeci2Hdr *d2_hdr = (sceDeci2Hdr *) opt.wptr;
    KJP_HDR *kjp_hdr = (KJP_HDR *) (d2_hdr + 1);
    FLAG_LIST *f_list = (FLAG_LIST *) (kjp_hdr + 1);

    opt.wlen = sizeof(sceDeci2Hdr) + sizeof(KJP_HDR) + sizeof(FLAG_LIST);

    d2_hdr->len = opt.wlen;
    d2_hdr->rsvd = 0;
    d2_hdr->proto = KJ_PROTO;
    d2_hdr->src = 'E';
    d2_hdr->dest = 'H';

    kjp_hdr->code = KJP_FLAG;
    kjp_hdr->result = result;

    for (i = 0; i < KJ_KAZU; i++) {
        f_list->recv[i] = KJ_GetRecvFlag(i);
        f_list->send[i] = KJ_GetSendFlag(i);
    }
    sceDeci2ExReqSend(opt.s, d2_hdr->dest);
}

/*
================
InitDeci2drv

Switched off: the link is never opened.
================
*/
int InitDeci2drv(void)
{
    return 0;
}
