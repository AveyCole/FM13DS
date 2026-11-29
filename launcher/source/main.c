/* FM13DS launcher -- one HOME Menu icon for every FM-1 firmware port (the Felucca
 * kit's ports, and JIANT, which brings its own core).
 *
 * Lists:
 *   - installed ports: SD titles whose UniqueId is in the ports' range
 *     0xF5100..0xF51EF (kit.mk APP_UNIQUE_ID, ports/jiant's RSF), and
 *   - any .cia in sdmc:/3ds/fm13ds/ (a port, or anything else you put there), and
 *     in sdmc:/3ds/felucca/, the folder this launcher used when it was FELUCCA.
 * A on an installed port launches it (aptSetChainloader: the launcher exits and
 * APT starts the port). A on a CIA that is not installed yet installs it from
 * the SD card first, then launches it. Y reinstalls from the SD copy (an update).
 *
 * FM-1 firmware packages (.fwsc) are NOT loadable: they are machine code for
 * the FM-1's JieLi pi32v2 CPU. Ports are built from source (kit/, or a firmware's own core).
 *
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>
#include <sys/stat.h>

#define PORT_DIR      "sdmc:/3ds/fm13ds"
#define PORT_DIR_FS   "/3ds/fm13ds"       /* the same, for FSUSER (ARCHIVE_SDMC) */
#define OLD_DIR       "sdmc:/3ds/felucca" /* (the FELUCCA launcher's folder: still read) */
#define OLD_DIR_FS    "/3ds/felucca"
#define UID_MIN       0xF5100u
#define UID_MAX       0xF51EFu
#define MAX_PORTS     64

typedef struct {
    u16 shortDesc[0x40];
    u16 longDesc[0x80];
    u16 publisher[0x40];
} SmdhTitle;

typedef struct {
    char magic[4];
    u16 version, reserved1;
    SmdhTitle titles[16];
    u8 ratings[0x10];
    u32 region, matchMakerId;
    u64 matchMakerBitId;
    u32 flags;
    u16 eulaVersion, reserved2;
    u32 optimalBannerFrame, streetpassId;
    u64 reserved3;
    u8 smallIcon[0x480];
    u16 bigIcon[0x900];                  /* 48x48 RGB565, 8x8 tiles, Morton order */
} Smdh;
_Static_assert(sizeof(Smdh) == 0x36C0, "SMDH layout");

typedef struct {
    u64 tid;                             /* title ID (from AM or from the CIA) */
    int installed;
    char cia[192];                       /* "" or sdmc path of a CIA for this title */
    char title[96], desc[160], author[96];
    int has_icon, tex_ready;
    u16 icon[0x900];
    C3D_Tex tex;
} Port;

static Port ports[MAX_PORTS];
static int n_ports, sel, scroll;
static char status[160];
static C2D_TextBuf tbuf;
static C3D_RenderTarget *top, *bot;
static u16 *stage;                       /* 64x64 linear staging for icon uploads */
static const Tex3DS_SubTexture icon_sub = { 48, 48, 0.0f, 0.0f, 48.0f / 64.0f, 48.0f / 64.0f };

#define COL_BG    C2D_Color32(0x14, 0x2A, 0x20, 0xFF)
#define COL_PANEL C2D_Color32(0x24, 0x3F, 0x30, 0xFF)
#define COL_TEXT  C2D_Color32(0xF6, 0xEF, 0xD8, 0xFF)
#define COL_DIM   C2D_Color32(0xB5, 0xBF, 0xA1, 0xFF)
#define COL_ACC   C2D_Color32(0xCD, 0x8B, 0x5B, 0xFF)
#define COL_LIME  C2D_Color32(0xA0, 0xBB, 0x7D, 0xFF)

/* ---------------------------------------------------------------- text */
static void text(float x, float y, float s, u32 c, const char *str)
{
    C2D_Text t;
    C2D_TextParse(&t, tbuf, str);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, s, s, c);
}

static void utf16_copy(char *dst, size_t cap, const u16 *src, size_t n)
{
    ssize_t k = utf16_to_utf8((uint8_t *)dst, src, cap - 1);
    if (k < 0) k = 0;
    if ((size_t)k > cap - 1) k = (ssize_t)cap - 1;
    dst[k] = 0;
    (void)n;
}

static void port_from_smdh(Port *p, const Smdh *s)
{
    const SmdhTitle *t = &s->titles[1];             /* English */
    if (!t->shortDesc[0]) t = &s->titles[0];
    utf16_copy(p->title, sizeof p->title, t->shortDesc, 0x40);
    utf16_copy(p->desc, sizeof p->desc, t->longDesc, 0x80);
    utf16_copy(p->author, sizeof p->author, t->publisher, 0x40);
    memcpy(p->icon, s->bigIcon, sizeof p->icon);
    p->has_icon = 1;
}

/* ---------------------------------------------------------------- icons */
/* SMDH icons are 8x8 tiles in Morton order (bit0 x0, bit1 y0, bit2 x1 ...).
 * Decoded to a linear 64x64 staging buffer, then tiled into the texture by
 * the GPU (DisplayTransfer), the same path the SLOOP 3DS shell uses for its
 * 240x240 display. Runs inside a frame (see the shell's P4 note). */
static const u8 MORTON[64] = {
     0,  1,  8,  9,  2,  3, 10, 11, 16, 17, 24, 25, 18, 19, 26, 27,
     4,  5, 12, 13,  6,  7, 14, 15, 20, 21, 28, 29, 22, 23, 30, 31,
    32, 33, 40, 41, 34, 35, 42, 43, 48, 49, 56, 57, 50, 51, 58, 59,
    36, 37, 44, 45, 38, 39, 46, 47, 52, 53, 60, 61, 54, 55, 62, 63,
};

static void icon_upload(Port *p)
{
    int tile, i;
    if (!stage || p->tex_ready || !p->has_icon) return;
    if (!C3D_TexInit(&p->tex, 64, 64, GPU_RGB565)) { p->has_icon = 0; return; }
    C3D_TexSetFilter(&p->tex, GPU_LINEAR, GPU_LINEAR);
    memset(stage, 0, 64 * 64 * 2);
    for (tile = 0; tile < 36; tile++) {
        int tx = (tile % 6) * 8, ty = (tile / 6) * 8;
        for (i = 0; i < 64; i++) {
            int pos = MORTON[i];
            stage[(ty + pos / 8) * 64 + tx + pos % 8] = p->icon[tile * 64 + i];
        }
    }
    GSPGPU_FlushDataCache(stage, 64 * 64 * 2);
    C3D_SyncDisplayTransfer((u32 *)stage, GX_BUFFER_DIM(64, 64),
        (u32 *)p->tex.data, GX_BUFFER_DIM(64, 64),
        GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(1)
        | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB565)
        | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB565)
        | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
    C3D_TexFlush(&p->tex);
    p->tex_ready = 1;
}

static void draw_icon(Port *p, float x, float y, float scale)
{
    if (p->has_icon) {
        icon_upload(p);
        if (p->tex_ready) {
            C2D_Image img = { &p->tex, &icon_sub };
            C2D_DrawImageAt(img, x, y, 0.5f, NULL, scale, scale);
            return;
        }
    }
    C2D_DrawRectSolid(x, y, 0.5f, 48 * scale, 48 * scale, COL_PANEL);
    {
        char c[2] = { p->title[0] ? p->title[0] : '?', 0 };
        text(x + 14 * scale, y + 8 * scale, 1.0f * scale, COL_ACC, c);
    }
}

/* ---------------------------------------------------------------- scanning */
static int read_title_smdh(u64 tid, Smdh *out)
{
    static const u32 file_path[5] = { 0x0, 0x0, 0x2, 0x6E6F6369, 0x0 };   /* ExeFS "icon" */
    u32 arch_path[4] = { (u32)tid, (u32)(tid >> 32), MEDIATYPE_SD, 0 };
    FS_Path ap = { PATH_BINARY, sizeof arch_path, arch_path };
    FS_Path fp = { PATH_BINARY, sizeof file_path, file_path };
    Handle h;
    u32 rd = 0;
    Result r;
    if (R_FAILED(FSUSER_OpenFileDirectly(&h, ARCHIVE_SAVEDATA_AND_CONTENT, ap, fp, FS_OPEN_READ, 0)))
        return -1;
    r = FSFILE_Read(h, &rd, 0, out, sizeof *out);
    FSFILE_Close(h);
    return (R_SUCCEEDED(r) && rd == sizeof *out && !memcmp(out->magic, "SMDH", 4)) ? 0 : -1;
}

static Result open_sd_file(const char *fs_path, Handle *h)
{
    return FSUSER_OpenFileDirectly(h, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""),
                                   fsMakePath(PATH_ASCII, fs_path), FS_OPEN_READ, 0);
}

static Port *port_for(u64 tid)
{
    int i;
    for (i = 0; i < n_ports; i++)
        if (ports[i].tid == tid) return &ports[i];
    if (n_ports >= MAX_PORTS) return NULL;
    memset(&ports[n_ports], 0, sizeof ports[0]);
    ports[n_ports].tid = tid;
    return &ports[n_ports++];
}

static int port_cmp(const void *a, const void *b)
{
    return strcasecmp(((const Port *)a)->title, ((const Port *)b)->title);
}

static void scan_dir(const char *dir, const char *dir_fs, Smdh *smdh)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        size_t n = strlen(e->d_name);
        char fsp[192];
        Handle h;
        AM_TitleEntry te;
        if (n < 5 || strcasecmp(e->d_name + n - 4, ".cia")) continue;
        snprintf(fsp, sizeof fsp, "%s/%s", dir_fs, e->d_name);
        if (R_FAILED(open_sd_file(fsp, &h))) continue;
        if (R_SUCCEEDED(AM_GetCiaFileInfo(MEDIATYPE_SD, &te, h))) {
            Port *p = port_for(te.titleID);
            if (p) {
                snprintf(p->cia, sizeof p->cia, "%s", fsp);
                if (!p->has_icon && R_SUCCEEDED(AM_GetCiaIcon(smdh, h)) && !memcmp(smdh->magic, "SMDH", 4))
                    port_from_smdh(p, smdh);
                if (!p->title[0]) snprintf(p->title, sizeof p->title, "%s", e->d_name);
            }
        }
        FSFILE_Close(h);
    }
    if (d) closedir(d);
}

static void scan(void)
{
    static Smdh smdh;
    u32 count = 0, got = 0, i;
    int j;
    for (j = 0; j < n_ports; j++)
        if (ports[j].tex_ready) C3D_TexDelete(&ports[j].tex);
    n_ports = 0;

    /* installed kit ports */
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) && count) {
        u64 *ids = malloc(count * sizeof(u64));
        if (ids && R_SUCCEEDED(AM_GetTitleList(&got, MEDIATYPE_SD, count, ids))) {
            for (i = 0; i < got; i++) {
                u32 uid = ((u32)ids[i] >> 8) & 0xFFFFFu;
                if ((ids[i] >> 32) != 0x00040000u || uid < UID_MIN || uid > UID_MAX) continue;
                Port *p = port_for(ids[i]);
                if (!p) break;
                p->installed = 1;
                if (read_title_smdh(ids[i], &smdh) == 0) port_from_smdh(p, &smdh);
                else snprintf(p->title, sizeof p->title, "Port %05lX", (unsigned long)uid);
            }
        }
        free(ids);
    }

    /* CIAs on the SD card: the old folder first, so a CIA in the new one wins */
    mkdir("sdmc:/3ds", 0777);
    mkdir(PORT_DIR, 0777);
    scan_dir(OLD_DIR, OLD_DIR_FS, &smdh);
    scan_dir(PORT_DIR, PORT_DIR_FS, &smdh);
    qsort(ports, (size_t)n_ports, sizeof ports[0], port_cmp);
    for (j = 0; j < n_ports; j++) ports[j].tex_ready = 0;   /* textures re-made after the sort */
    if (sel >= n_ports) sel = n_ports ? n_ports - 1 : 0;
    snprintf(status, sizeof status, n_ports ? "%d port%s" : "No ports yet",
             n_ports, n_ports == 1 ? "" : "s");
}

/* ---------------------------------------------------------------- install */
static void draw_progress(const char *what, u64 done, u64 total)
{
    char b[96];
    float f = total ? (float)done / (float)total : 0.0f;
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(tbuf);
    C2D_TargetClear(bot, COL_BG);
    C2D_SceneBegin(bot);
    text(16, 80, 0.6f, COL_TEXT, what);
    C2D_DrawRectSolid(16, 110, 0.5f, 288, 12, COL_PANEL);
    C2D_DrawRectSolid(16, 110, 0.5f, 288 * f, 12, COL_ACC);
    snprintf(b, sizeof b, "%llu / %llu KB", (unsigned long long)(done / 1024), (unsigned long long)(total / 1024));
    text(16, 130, 0.5f, COL_DIM, b);
    C3D_FrameEnd(0);
}

static int install(Port *p)
{
    Handle f, cia;
    u64 size = 0, off = 0;
    u32 rd, wr;
    u8 *buf;
    Result r;
    if (!p->cia[0]) return -1;
    if (R_FAILED(open_sd_file(p->cia, &f))) return -1;
    FSFILE_GetSize(f, &size);
    buf = malloc(0x40000);
    if (!buf) { FSFILE_Close(f); return -1; }
    r = AM_StartCiaInstall(MEDIATYPE_SD, &cia);
    while (R_SUCCEEDED(r) && off < size) {
        r = FSFILE_Read(f, &rd, off, buf, 0x40000);
        if (R_FAILED(r) || !rd) { if (R_SUCCEEDED(r)) r = -1; break; }
        r = FSFILE_Write(cia, &wr, off, buf, rd, 0);
        off += rd;
        draw_progress("Installing from the SD card...", off, size);
    }
    if (R_SUCCEEDED(r)) r = AM_FinishCiaInstall(cia);
    else AM_CancelCIAInstall(cia);
    free(buf);
    FSFILE_Close(f);
    if (R_FAILED(r)) {
        snprintf(status, sizeof status, "Install failed: 0x%08lX", (unsigned long)r);
        return -1;
    }
    p->installed = 1;
    return 0;
}

/* ---------------------------------------------------------------- UI */
#define ROW_H 30
#define ROWS  7

static void draw_top(void)
{
    C2D_TargetClear(top, COL_BG);
    C2D_SceneBegin(top);
    text(16, 10, 0.75f, COL_LIME, "FM13DS");
    text(118, 16, 0.5f, COL_DIM, "FM-1 firmwares for 3DS");
    if (!n_ports) {
        text(16, 70, 0.55f, COL_TEXT, "No ports installed or on the SD card.");
        text(16, 96, 0.5f, COL_DIM, "Copy the port .cia files (or build them: make cia)");
        text(16, 114, 0.5f, COL_DIM, "to sdmc:/3ds/fm13ds/ - then press X.");
        text(16, 150, 0.45f, COL_DIM, "FM-1 .fwsc packages can't run here: they are code for");
        text(16, 166, 0.45f, COL_DIM, "the FM-1's own chip. Ports are rebuilt from source.");
    } else {
        Port *p = &ports[sel];
        char b[96];
        draw_icon(p, 16, 48, 2.0f);
        text(128, 52, 0.75f, COL_TEXT, p->title);
        text(128, 80, 0.5f, COL_DIM, p->author);
        text(128, 104, 0.45f, COL_DIM, p->desc);
        snprintf(b, sizeof b, "%016llX", (unsigned long long)p->tid);
        text(128, 128, 0.42f, COL_DIM, b);
        if (p->installed)
            text(16, 170, 0.55f, COL_LIME, p->cia[0] ? "Installed - A start, Y reinstall from SD" : "Installed - A start");
        else
            text(16, 170, 0.55f, COL_ACC, "On the SD card - A installs it, then starts it");
    }
    text(16, 214, 0.45f, COL_DIM, status);
}

static void draw_bottom(void)
{
    int i;
    C2D_TargetClear(bot, COL_BG);
    C2D_SceneBegin(bot);
    for (i = 0; i < ROWS && scroll + i < n_ports; i++) {
        Port *p = &ports[scroll + i];
        float y = 4 + i * ROW_H;
        if (scroll + i == sel) C2D_DrawRectSolid(0, y, 0.5f, 320, ROW_H - 2, COL_PANEL);
        draw_icon(p, 6, y + 2, 0.5f);
        text(40, y + 6, 0.55f, scroll + i == sel ? COL_TEXT : COL_DIM, p->title);
        text(262, y + 8, 0.42f, p->installed ? COL_LIME : COL_ACC, p->installed ? "READY" : "SD");
    }
    text(6, 222, 0.42f, COL_DIM, "A start  Y reinstall  X rescan  START quit");
}

static void clamp_sel(void)
{
    if (sel < 0) sel = 0;
    if (sel >= n_ports) sel = n_ports - 1;
    if (sel < 0) sel = 0;
    if (sel < scroll) scroll = sel;
    if (sel >= scroll + ROWS) scroll = sel - ROWS + 1;
}

int main(int argc, char **argv)
{
    int launch = -1;
    (void)argc; (void)argv;
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(4096);
    stage = linearAlloc(64 * 64 * 2);
    amInit();
    scan();

    while (aptMainLoop()) {
        u32 down;
        hidScanInput();
        down = hidKeysDown();
        if (down & KEY_START) break;
        if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) { sel++; clamp_sel(); }
        if (down & (KEY_DUP | KEY_CPAD_UP)) { sel--; clamp_sel(); }
        if (down & KEY_DRIGHT) { sel += ROWS; clamp_sel(); }
        if (down & KEY_DLEFT) { sel -= ROWS; clamp_sel(); }
        if (down & KEY_X) { scan(); clamp_sel(); }
        if (down & KEY_TOUCH) {
            touchPosition t;
            hidTouchRead(&t);
            if (t.py < 4 + ROWS * ROW_H) {
                int r = scroll + (t.py - 4) / ROW_H;
                if (r >= 0 && r < n_ports) {
                    if (r == sel) down |= KEY_A;   /* tap the selected row again: start it */
                    sel = r;
                }
            }
        }
        if (n_ports && (down & KEY_Y) && ports[sel].cia[0]) {
            if (install(&ports[sel]) == 0) snprintf(status, sizeof status, "Reinstalled %s", ports[sel].title);
        }
        if (n_ports && (down & KEY_A)) {
            Port *p = &ports[sel];
            if (!p->installed && install(p) != 0) {
                /* status says why */
            } else {
                launch = sel;
                break;
            }
        }
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(tbuf);
        draw_top();
        draw_bottom();
        C3D_FrameEnd(0);
    }

    if (launch >= 0) aptSetChainloader(ports[launch].tid, MEDIATYPE_SD);
    {
        int j;
        for (j = 0; j < n_ports; j++)
            if (ports[j].tex_ready) C3D_TexDelete(&ports[j].tex);
    }
    if (stage) linearFree(stage);
    amExit();
    C2D_TextBufDelete(tbuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
