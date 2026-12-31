/* Dash en un escritorio (Dash 3.0, fase E4; docs/DASH3_LOOP.md): la parte de intuition.library y graphics.library
   que usan los runtimes de Dash (ventanas, EventLoop, gfx_*), imitada sobre SDL3 en amiga_gui.c. Los runtimes la
   usan como en el Amiga, sin cambios.

   Es una cabecera propia, de 64 bits: los punteros son de 64 bits y las estructuras no tienen la disposición del
   Amiga (nadie las lee como bytes del Amiga), pero los campos que tocan los runtimes están con su nombre y su tipo.
   Los valores de las constantes son los del NDK 3.x.

   Hay tres clases de cosas aquí:
   - lo hecho en amiga_gui.c (ventanas, mensajes, dibujo en un búfer de 8 bits con paleta, texto, bitmaps, blits);
   - lo que responde "no hay" como en un Amiga al que le falta (OpenScreenTags, GetSprite, NewDTObject... dan NULL o
     -1, y el runtime sigue por su camino de error);
   - lo declarado y sin hacer (copper, chipset, interrupciones...): un programa que lo use de verdad no enlaza, y el
     error del enlazador dice qué falta. El runtime de gráficos lo trae todo en el mismo bloque, y clang no emite las
     funciones static que nadie llama: así un programa que no lo usa compila y enlaza.

   La incluye el C del programa (compiler/codegen.py: _dashos_port, con DASH_HOST) detrás de dash_dashos.h, en lugar
   de las cabeceras del NDK, que se quitan. */
#ifndef DASH_AMIGA_GUI_H
#define DASH_AMIGA_GUI_H

#include "dash_dashos.h"

/* (en DashOS mismo, sin biblioteca de C completa ni SDL: amiga_gui.c va sin pantalla, con DASH_SIN_SDL; E12a C3) */
/* (fontweb solo toma de aquí TextFont y Node: sin pedir SDL3, que un programa de consola por el directo no enlazaba
   donde no hay SDL3: tools/anfitrion.py HOST_DEFINES; lo vio dash3-release en un Debian 12 limpio) */
#if __STDC_HOSTED__ && !defined(DASH_SIN_LIB_SDL)
#pragma comment(lib, "SDL3")
#endif

typedef uintptr_t IPTR;           /* un valor de etiqueta: cabe un puntero (como en AROS) */
typedef UBYTE *PLANEPTR;
typedef ULONG Tag;
typedef char TEXT;
typedef struct tPoint { WORD x, y; } Point;
typedef APTR DisplayInfoHandle;
typedef struct _Object Object;   /* (datatypes: opaco) */

/* ---------------------------------------------------------------------------------------------------------------
   exec: nodos, listas, puertos y mensajes */
#define NT_UNKNOWN 0
#define NT_INTERRUPT 2
#define NT_MSGPORT 4
#define NT_MESSAGE 5
#define NT_REPLYMSG 7
#define NT_FONT 12
#define NT_PROCESS 13
#define PA_SIGNAL 0
#define SIGBREAKF_CTRL_C (1L << 12)
#define SIGBREAKF_CTRL_D (1L << 13)
#define SIGBREAKF_CTRL_E (1L << 14)
#define SIGBREAKF_CTRL_F (1L << 15)
#define AFF_68010 (1L << 0)
#define AFF_68020 (1L << 1)
#define AFF_68030 (1L << 2)
#define AFF_68040 (1L << 3)
#define AFF_68881 (1L << 4)
#define AFF_68882 (1L << 5)
#define AFF_FPU40 (1L << 6)
#define AFF_68060 (1L << 7)

struct Node {
    struct Node *ln_Succ, *ln_Pred;
    UBYTE ln_Type;
    BYTE ln_Pri;
    char *ln_Name;
};
struct MinNode { struct MinNode *mln_Succ, *mln_Pred; };
struct List {
    struct Node *lh_Head, *lh_Tail, *lh_TailPred;
    UBYTE lh_Type, l_pad;
};
struct MinList { struct MinNode *mlh_Head, *mlh_Tail, *mlh_TailPred; };
struct Library {
    struct Node lib_Node;
    UBYTE lib_Flags, lib_pad;
    UWORD lib_NegSize, lib_PosSize, lib_Version, lib_Revision;
    APTR lib_IdString;
    ULONG lib_Sum;
    UWORD lib_OpenCnt;
};
struct ExecBase {                 /* (solo lo que se mira: el procesador) */
    struct Library LibNode;
    UWORD AttnFlags;
};
extern struct ExecBase *SysBase;
struct Task {                     /* (la del programa: FindTask(NULL)) */
    struct Node tc_Node;
    ULONG tc_SigAlloc, tc_SigWait, tc_SigRecvd;
    APTR tc_TrapCode, tc_UserData;
};
struct MsgPort {
    struct Node mp_Node;
    UBYTE mp_Flags, mp_SigBit;
    APTR mp_SigTask;
    struct List mp_MsgList;
};
/* el proceso del programa (FindTask(NULL)): sin CLI ni directorio de casa (los runtimes miran si los hay) */
struct Process {
    struct Task pr_Task;
    BPTR pr_HomeDir, pr_CLI;
    APTR pr_WindowPtr;
};
struct CommandLineInterface { BPTR cli_CommandName; };
#define BADDR(x) ((APTR)((IPTR)(x) << 2))
struct Message {
    struct Node mn_Node;
    struct MsgPort *mn_ReplyPort;
    UWORD mn_Length;
};
struct SignalSemaphore { struct Node ss_Link; WORD ss_NestCount; struct Task *ss_Owner; };
struct Interrupt {
    struct Node is_Node;
    APTR is_Data;
    void (*is_Code)(void);
};
struct Device { struct Library dd_Library; };
struct Unit { struct MsgPort unit_MsgPort; UBYTE unit_flags, unit_pad; UWORD unit_OpenCnt; };
struct IORequest {
    struct Message io_Message;
    struct Device *io_Device;
    struct Unit *io_Unit;
    UWORD io_Command;
    UBYTE io_Flags;
    BYTE io_Error;
};
struct IOStdReq {
    struct Message io_Message;
    struct Device *io_Device;
    struct Unit *io_Unit;
    UWORD io_Command;
    UBYTE io_Flags;
    BYTE io_Error;
    ULONG io_Actual, io_Length;
    APTR io_Data;
    ULONG io_Offset;
};
#define CMD_NONSTD 9
#define IOF_QUICK 1
#define IOERR_ABORTED (-2)

/* timer.device: TR_ADDREQUEST (On Timer de EventLoop) */
#define TIMERNAME "timer.device"
#define UNIT_MICROHZ 0
#define UNIT_VBLANK 1
#define TR_ADDREQUEST CMD_NONSTD
#define TR_GETSYSTIME (CMD_NONSTD + 1)
/* keyboard.device: la matriz de teclas (16 bytes, un bit por código del Amiga) */
#define KBD_READMATRIX (CMD_NONSTD + 1)
/* input.device: declarado, no se abre (OpenDevice falla: los runtimes siguen sin él) */
#define IND_WRITEEVENT (CMD_NONSTD + 0)
struct timerequest {
    struct IORequest tr_node;
    struct { union { ULONG tv_sec, tv_secs; }; union { ULONG tv_usec, tv_micro; }; } tr_time;
};

struct Library *OpenLibrary(CONST_STRPTR name, ULONG version);
void CloseLibrary(struct Library *lib);
struct Task *FindTask(CONST_STRPTR name);
void Forbid(void);
void Permit(void);
void Disable(void);
void Enable(void);
ULONG Wait(ULONG signals);
ULONG SetSignal(ULONG newsig, ULONG mask);
BYTE AllocSignal(LONG n);
void FreeSignal(LONG n);
void Signal(struct Task *task, ULONG signals);
struct MsgPort *CreateMsgPort(void);
void DeleteMsgPort(struct MsgPort *port);
struct Message *GetMsg(struct MsgPort *port);
void PutMsg(struct MsgPort *port, struct Message *msg);
void ReplyMsg(struct Message *msg);
struct Message *WaitPort(struct MsgPort *port);
void AddTail(struct List *list, struct Node *node);
void AddHead(struct List *list, struct Node *node);
struct Node *RemHead(struct List *list);
void Remove(struct Node *node);
void NewList(struct List *list);
void CopyMemQuick(const void *src, void *dst, ULONG size);
ULONG TypeOfMem(const void *p);
void AddIntServer(LONG n, struct Interrupt *is);
void RemIntServer(LONG n, struct Interrupt *is);
BYTE OpenDevice(CONST_STRPTR name, ULONG unit, struct IORequest *io, ULONG flags);
void CloseDevice(struct IORequest *io);
struct IORequest *CreateIORequest(struct MsgPort *port, ULONG size);
void DeleteIORequest(struct IORequest *io);
BYTE DoIO(struct IORequest *io);
void SendIO(struct IORequest *io);
struct IORequest *CheckIO(struct IORequest *io);
BYTE WaitIO(struct IORequest *io);
void AbortIO(struct IORequest *io);

/* ---------------------------------------------------------------------------------------------------------------
   utility: etiquetas y ganchos */
#define TAG_DONE 0UL
#define TAG_END 0UL
#define TAG_IGNORE 1UL
#define TAG_MORE 2UL
#define TAG_SKIP 3UL
#define TAG_USER 0x80000000UL
struct TagItem { Tag ti_Tag; IPTR ti_Data; };
struct Hook {
    struct MinNode h_MinNode;
    IPTR (*h_Entry)(void);
    IPTR (*h_SubEntry)(void);
    APTR h_Data;
};

/* ---------------------------------------------------------------------------------------------------------------
   graphics: bitmaps, RastPort, texto, capas */
#define BMB_CLEAR 0
#define BMB_DISPLAYABLE 1
#define BMB_INTERLEAVED 2
#define BMB_STANDARD 3
#define BMB_MINPLANES 4
#define BMF_CLEAR (1L << BMB_CLEAR)
#define BMF_DISPLAYABLE (1L << BMB_DISPLAYABLE)
#define BMF_INTERLEAVED (1L << BMB_INTERLEAVED)
#define BMF_STANDARD (1L << BMB_STANDARD)
#define BMF_MINPLANES (1L << BMB_MINPLANES)
#define BMA_HEIGHT 0
#define BMA_DEPTH 4
#define BMA_WIDTH 8
#define BMA_FLAGS 12
#define JAM1 0
#define JAM2 1
#define COMPLEMENT 2
#define INVERSVID 4
#define FRST_DOT 0x01
#define ONE_DOT 0x02
#define DBUFFER 0x04
#define AREAOUTLINE 0x08
#define NOCROSSFILL 0x20
#define FS_NORMAL 0
#define FSF_UNDERLINED 0x01
#define FSF_BOLD 0x02
#define FSF_ITALIC 0x04
#define FSF_EXTENDED 0x08
#define FPF_ROMFONT 0x01
#define FPF_DISKFONT 0x02
#define FPF_DESIGNED 0x40
#define FPF_PROPORTIONAL 0x20
#define RASSIZE(w, h) ((ULONG)(h) * ((((ULONG)(w) + 15) >> 3) & 0xFFFE))
#define LAYERSIMPLE 1
#define LAYERSMART 2
#define LAYERSUPER 4
#define LAYERBACKDROP 0x40
#define LAYERS_BACKFILL ((struct Hook *)0)
#define LAYERS_NOBACKFILL ((struct Hook *)1)
#define DASH_BM_CHUNKY 0x44415348UL   /* (Flags privado de amiga_gui.c: bitmap de 8 bits por píxel) */
#define DASH_BM_RGB 0x52474233UL      /* (el de color directo: un 0x00RRGGBB por píxel) */

struct Rectangle { WORD MinX, MinY, MaxX, MaxY; };
struct RegionRectangle { struct RegionRectangle *Next, *Prev; struct Rectangle bounds; };
struct Region { struct Rectangle bounds; struct RegionRectangle *RegionRectangle; };
struct BitMap {
    UWORD BytesPerRow;
    UWORD Rows;
    UBYTE Flags;
    UBYTE Depth;
    UWORD pad;
    PLANEPTR Planes[8];
    /* lo de amiga_gui.c: un bitmap suyo tiene un byte por píxel en Planes[0] (como uno de RTG) */
    ULONG chunky;                 /* DASH_BM_CHUNKY si es suyo */
    LONG width;
    ULONG gen;                    /* cambia con cada dibujo (para no enseñar dos veces lo mismo) */
};
struct TextAttr {
    STRPTR ta_Name;
    UWORD ta_YSize;
    UBYTE ta_Style, ta_Flags;
};
struct TextFont {
    struct Message tf_Message;
    UWORD tf_YSize;
    UBYTE tf_Style, tf_Flags;
    UWORD tf_XSize, tf_Baseline, tf_BoldSmear, tf_Accessors;
    UBYTE tf_LoChar, tf_HiChar;
    APTR tf_CharData;
    UWORD tf_Modulo;
    APTR tf_CharLoc, tf_CharSpace, tf_CharKern;
};
struct TextExtent { UWORD te_Width, te_Height; struct Rectangle te_Extent; };
struct TmpRas { BYTE *RasPtr; LONG Size; };
struct AreaInfo {
    WORD *VctrTbl, *VctrPtr;
    BYTE *FlagTbl, *FlagPtr;
    WORD Count, MaxCount, FirstX, FirstY;
};
struct Layer_Info {
    struct Layer *top_layer;
    struct Rectangle bounds;
    UWORD Flags;
};
struct Layer {
    struct Layer *front, *back;
    struct ClipRect *ClipRect;
    struct RastPort *rp;
    struct Rectangle bounds;
    UWORD priority, Flags;
    struct BitMap *SuperBitMap;
    APTR Window;
    WORD Scroll_X, Scroll_Y;
    struct Layer_Info *LayerInfo;
    struct Hook *BackFill;
    struct Region *ClipRegion;
    WORD Width, Height;
};
struct RastPort {
    struct Layer *Layer;
    struct BitMap *BitMap;
    UWORD *AreaPtrn;
    struct TmpRas *TmpRas;
    struct AreaInfo *AreaInfo;
    struct GelsInfo *GelsInfo;
    UBYTE Mask;
    BYTE FgPen, BgPen, AOlPen, DrawMode, AreaPtSz, linpatcnt, dummy;
    UWORD Flags, LinePtrn;
    WORD cp_x, cp_y;
    UBYTE minterms[8];
    WORD PenWidth, PenHeight;
    struct TextFont *Font;
    UBYTE AlgoStyle, TxFlags;
    UWORD TxHeight, TxWidth, TxBaseline;
    WORD TxSpacing;
    APTR *RP_User;
    ULONG longreserved[2];
    UWORD wordreserved[7];
    UBYTE reserved[8];
};
struct BitScaleArgs {
    UWORD bsa_SrcX, bsa_SrcY, bsa_SrcWidth, bsa_SrcHeight, bsa_XSrcFactor, bsa_YSrcFactor;
    UWORD bsa_DestX, bsa_DestY, bsa_DestWidth, bsa_DestHeight, bsa_XDestFactor, bsa_YDestFactor;
    struct BitMap *bsa_SrcBitMap, *bsa_DestBitMap;
    ULONG bsa_Flags;
    UWORD bsa_XDDA, bsa_YDDA;
    LONG bsa_Reserved1, bsa_Reserved2;
};

/* pantallas del chipset: vistas, ViewPort, paleta, copper, sprites (las estructuras; casi nada hecho) */
#define GENLOCK_VIDEO 0x0002
#define LACE 0x0004
#define DOUBLESCAN 0x0008
#define SUPERHIRES 0x0020
#define PFBA 0x0040
#define EXTRA_HALFBRITE 0x0080
#define GENLOCK_AUDIO 0x0100
#define DUALPF 0x0400
#define HAM 0x0800
#define EXTENDED_MODE 0x1000
#define VP_HIDE 0x2000
#define SPRITES 0x4000
#define HIRES 0x8000
#define GFXF_HR_AGNUS 1
#define GFXF_HR_DENISE 2
#define GFXF_AA_ALICE 4
#define GFXF_AA_LISA 8
/* SetChipRev: fuera del Amiga no hay chips que elegir (la pantalla de scroll de 8 planos la pide en AGA) */
#define SETCHIPREV_BEST 0xFFFFFFFFUL
static inline ULONG SetChipRev(ULONG want) { (void)want; return 0; }
/* las bases de color de los sprites pares e impares (VideoControl), para el multiplexor de sprites */
#define VTAG_SPEVEN_BASE_SET 0x8000002CUL
#define VTAG_SPODD_BASE_SET 0x8000002DUL
#define SPRITE_ATTACHED 0x80
#define SPRITEA_Width 0x81000000UL
#define SPRITEA_XReplication 0x81000002UL
#define SPRITEA_YReplication 0x81000004UL
#define SPRITEA_OutputHeight 0x81000006UL
#define SPRITEA_Attached 0x81000008UL
#define GSTAG_SPRITE_NUM 0x82000020UL
#define GSTAG_ATTACHED 0x82000022UL
#define GSTAG_SOFTSPRITE 0x82000024UL
#define OBP_Precision 0x84000000UL
#define OBP_FailIfBad 0x84000001UL
#define PRECISION_EXACT (-1)
#define PRECISION_IMAGE 0
#define PRECISION_ICON 16
#define PRECISION_GUI 32
#define INVALID_ID 0xFFFFFFFFU
#define LORES_KEY 0x00000000UL
#define HIRES_KEY 0x00008000UL
#define PAL_MONITOR_ID 0x00021000UL
#define NTSC_MONITOR_ID 0x00011000UL
#define DTAG_DISP 0x80000000UL
#define DTAG_DIMS 0x80001000UL
#define DIPF_IS_LACE 0x00000001
#define DIPF_IS_DUALPF 0x00000002
#define DIPF_IS_PF2PRI 0x00000004
#define DIPF_IS_HAM 0x00000008
#define DIPF_IS_SPRITES 0x00000040
#define DIPF_IS_EXTRAHALFBRITE 0x00001000
#define DIPF_IS_FOREIGN 0x80000000UL
#define BIDTAG_DIPFMustHave 0x80000001UL
#define BIDTAG_DIPFMustNotHave 0x80000002UL
#define BIDTAG_ViewPort 0x80000003UL
#define BIDTAG_NominalWidth 0x80000004UL
#define BIDTAG_NominalHeight 0x80000005UL
#define BIDTAG_DesiredWidth 0x80000006UL
#define BIDTAG_DesiredHeight 0x80000007UL
#define BIDTAG_Depth 0x80000008UL
#define BIDTAG_MonitorID 0x80000009UL

struct ColorMap {
    UBYTE Flags, Type;
    UWORD Count;
    APTR ColorTable;
    struct ViewPortExtra *cm_vpe;
    APTR LowColorBits;
    UBYTE TransparencyPlane, SpriteResolution, SpriteResDefault, AuxFlags;
    struct ViewPort *cm_vp;
    APTR NormalDisplayInfo, CoerceDisplayInfo;
    struct TagItem *cm_batch_items;
    ULONG VPModeID;
};
struct RasInfo {
    struct RasInfo *Next;
    struct BitMap *BitMap;
    WORD RxOffset, RyOffset;
};
struct CopIns;
struct CopList {
    struct CopList *Next, *_CopList;
    struct ViewPort *_ViewPort;
    struct CopIns *CopIns, *CopPtr;
    UWORD *CopLStart, *CopSStart;
    WORD Count, MaxCount, DyOffset;
    UWORD SLRepeat, Flags;
};
struct UCopList {
    struct UCopList *Next;
    struct CopList *FirstCopList, *CopList;
};
struct cprlist {
    struct cprlist *Next;
    UWORD *start;
    WORD MaxCount;
};
struct ViewPort {
    struct ViewPort *Next;
    struct ColorMap *ColorMap;
    struct CopList *DspIns, *SprIns, *ClrIns;
    struct UCopList *UCopIns;
    WORD DWidth, DHeight, DxOffset, DyOffset;
    UWORD Modes;
    UBYTE SpritePriorities, ExtendedModes;
    struct RasInfo *RasInfo;
};
struct View {
    struct ViewPort *ViewPort;
    struct cprlist *LOFCprList, *SHFCprList;
    WORD DyOffset, DxOffset;
    UWORD Modes;
};
struct SimpleSprite {
    UWORD *posctldata;
    UWORD height, x, y, num;
};
struct ExtSprite {
    struct SimpleSprite es_SimpleSprite;
    UWORD es_wordwidth, es_flags;
};
struct GfxBase {
    struct Library LibNode;
    struct View *ActiView;
    struct TextFont *DefaultFont;
    UWORD Modes;
    UWORD DisplayFlags;
    UWORD NormalDisplayRows, NormalDisplayColumns;
    UBYTE ChipRevBits0, MemType;
    UWORD SpriteWidth;
};
extern struct GfxBase *GfxBase;
struct QueryHeader { ULONG StructID, DisplayID, SkipID, Length; };
struct DisplayInfo {
    struct QueryHeader Header;
    UWORD NotAvailable;
    ULONG PropertyFlags;
    Point Resolution;
    UWORD PixelSpeed, NumStdSprites, PaletteRange;
    Point SpriteResolution;
    UBYTE pad[4];
    UBYTE RedBits, GreenBits, BlueBits;
    UBYTE pad2[5];
    ULONG reserved[2];
};

/* el copper desde C: las macros de gfxmacros.h */
#define CINIT(c, n) UCopperListInit((c), (n))
#define CMOVE(c, a, b) { CMove((c), (void *)&(a), (b)); CBump(c); }
#define CWAIT(c, a, b) { CWait((c), (a), (b)); CBump(c); }
#define CEND(c) { CWAIT((c), 10000, 255); }
#define SetAfPt(w, p, n) { (w)->AreaPtrn = (p); (w)->AreaPtSz = (n); }
#define SetDrPt(w, p) { (w)->LinePtrn = (p); (w)->Flags |= FRST_DOT; (w)->linpatcnt = 15; }
#define SetOPen(w, c) { (w)->AOlPen = (c); (w)->Flags |= AREAOUTLINE; }
#define BNDRYOFF(w) { (w)->Flags &= ~AREAOUTLINE; }

/* graphics.library */
void InitRastPort(struct RastPort *rp);
void InitBitMap(struct BitMap *bm, LONG depth, LONG width, LONG height);
struct BitMap *AllocBitMap(ULONG width, ULONG height, ULONG depth, ULONG flags, const struct BitMap *friend_bm);
void FreeBitMap(struct BitMap *bm);
ULONG GetBitMapAttr(const struct BitMap *bm, ULONG attr);
PLANEPTR AllocRaster(ULONG width, ULONG height);
void FreeRaster(PLANEPTR p, ULONG width, ULONG height);
void SetAPen(struct RastPort *rp, ULONG pen);
void SetBPen(struct RastPort *rp, ULONG pen);
void SetDrMd(struct RastPort *rp, ULONG mode);
ULONG GetAPen(struct RastPort *rp);
ULONG GetBPen(struct RastPort *rp);
ULONG GetDrMd(struct RastPort *rp);
void SetRast(struct RastPort *rp, ULONG pen);
void Move(struct RastPort *rp, LONG x, LONG y);
void Draw(struct RastPort *rp, LONG x, LONG y);
void RectFill(struct RastPort *rp, LONG x1, LONG y1, LONG x2, LONG y2);
LONG WritePixel(struct RastPort *rp, LONG x, LONG y);
LONG ReadPixel(struct RastPort *rp, LONG x, LONG y);
void DrawEllipse(struct RastPort *rp, LONG cx, LONG cy, LONG rx, LONG ry);
void PolyDraw(struct RastPort *rp, LONG count, const WORD *xy);
void ScrollRaster(struct RastPort *rp, LONG dx, LONG dy, LONG x1, LONG y1, LONG x2, LONG y2);
LONG Text(struct RastPort *rp, CONST_STRPTR s, ULONG n);
WORD TextLength(struct RastPort *rp, CONST_STRPTR s, ULONG n);
WORD TextExtent(struct RastPort *rp, CONST_STRPTR s, LONG n, struct TextExtent *te);
ULONG TextFit(struct RastPort *rp, CONST_STRPTR s, ULONG n, struct TextExtent *te, struct TextExtent *ce,
              LONG dir, ULONG width, ULONG height);
LONG SetFont(struct RastPort *rp, struct TextFont *font);
struct TextFont *OpenFont(struct TextAttr *ta);
void CloseFont(struct TextFont *font);
ULONG SetSoftStyle(struct RastPort *rp, ULONG style, ULONG enable);
ULONG AskSoftStyle(struct RastPort *rp);
LONG BltBitMap(const struct BitMap *src, LONG sx, LONG sy, struct BitMap *dst, LONG dx, LONG dy, LONG w, LONG h,
               ULONG minterm, ULONG mask, PLANEPTR temp);
void BltBitMapRastPort(const struct BitMap *src, LONG sx, LONG sy, struct RastPort *dst, LONG dx, LONG dy, LONG w,
                       LONG h, ULONG minterm);
void BltMaskBitMapRastPort(const struct BitMap *src, LONG sx, LONG sy, struct RastPort *dst, LONG dx, LONG dy,
                           LONG w, LONG h, ULONG minterm, PLANEPTR mask);
void BltTemplate(const UBYTE *src, LONG sx, LONG mod, struct RastPort *rp, LONG dx, LONG dy, LONG w, LONG h);
void ClipBlit(struct RastPort *src, LONG sx, LONG sy, struct RastPort *dst, LONG dx, LONG dy, LONG w, LONG h,
              ULONG minterm);
void BltClear(PLANEPTR p, ULONG bytes, ULONG flags);
void WriteChunkyPixels(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, const UBYTE *array, LONG bpr);
LONG WritePixelArray8(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, UBYTE *array, struct RastPort *tmp);
LONG ReadPixelArray8(struct RastPort *rp, ULONG x1, ULONG y1, ULONG x2, ULONG y2, UBYTE *array, struct RastPort *tmp);
ULONG BitMapScale(struct BitScaleArgs *bsa);
void WaitTOF(void);
void WaitBlit(void);
void OwnBlitter(void);
void DisownBlitter(void);
void SetRGB4(struct ViewPort *vp, LONG n, ULONG r, ULONG g, ULONG b);
void SetRGB32(struct ViewPort *vp, ULONG n, ULONG r, ULONG g, ULONG b);
void SetRGB32CM(struct ColorMap *cm, ULONG n, ULONG r, ULONG g, ULONG b);
void LoadRGB4(struct ViewPort *vp, const UWORD *colors, LONG count);
void LoadRGB32(struct ViewPort *vp, const ULONG *table);
void GetRGB32(const struct ColorMap *cm, ULONG first, ULONG n, ULONG *table);
ULONG GetRGB4(struct ColorMap *cm, LONG n);
LONG ObtainBestPenA(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, const struct TagItem *tags);
LONG ObtainBestPen(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, ...);
LONG ObtainPen(struct ColorMap *cm, ULONG n, ULONG r, ULONG g, ULONG b, ULONG flags);
void ReleasePen(struct ColorMap *cm, ULONG n);
LONG FindColor(struct ColorMap *cm, ULONG r, ULONG g, ULONG b, LONG maxpen);
/* áreas y rellenos */
void InitArea(struct AreaInfo *ai, APTR buffer, LONG max);
void InitTmpRas(struct TmpRas *tr, PLANEPTR buffer, LONG size);
LONG AreaMove(struct RastPort *rp, LONG x, LONG y);
LONG AreaDraw(struct RastPort *rp, LONG x, LONG y);
LONG AreaEllipse(struct RastPort *rp, LONG cx, LONG cy, LONG rx, LONG ry);
LONG AreaEnd(struct RastPort *rp);
BOOL Flood(struct RastPort *rp, ULONG mode, LONG x, LONG y);
/* modos de pantalla, copper, sprites, vistas (declarado; ver arriba) */
ULONG GetVPModeID(const struct ViewPort *vp);
ULONG BestModeIDA(const struct TagItem *tags);
ULONG BestModeID(Tag tag, ...);
ULONG ModeNotAvailable(ULONG id);
DisplayInfoHandle FindDisplayInfo(ULONG id);
ULONG GetDisplayInfoData(DisplayInfoHandle h, APTR buf, ULONG size, ULONG tag, ULONG id);
struct UCopList *UCopperListInit(struct UCopList *ucl, LONG n);
void CMove(struct UCopList *ucl, void *reg, LONG value);
void CWait(struct UCopList *ucl, LONG v, LONG h);
void CBump(struct UCopList *ucl);
void FreeCopList(struct CopList *cl);
void FreeVPortCopLists(struct ViewPort *vp);
ULONG MakeVPort(struct View *view, struct ViewPort *vp);
ULONG MrgCop(struct View *view);
void LoadView(struct View *view);
void ScrollVPort(struct ViewPort *vp);
LONG VideoControl(struct ColorMap *cm, struct TagItem *tags);
LONG GetSprite(struct SimpleSprite *sprite, LONG n);
void FreeSprite(LONG n);
void ChangeSprite(struct ViewPort *vp, struct SimpleSprite *sprite, UWORD *data);
void MoveSprite(struct ViewPort *vp, struct SimpleSprite *sprite, LONG x, LONG y);
struct ExtSprite *AllocSpriteDataA(const struct BitMap *bm, const struct TagItem *tags);
struct ExtSprite *AllocSpriteData(const struct BitMap *bm, Tag tag, ...);
void FreeSpriteData(struct ExtSprite *sprite);
LONG GetExtSpriteA(struct ExtSprite *sprite, const struct TagItem *tags);
LONG GetExtSprite(struct ExtSprite *sprite, Tag tag, ...);
LONG ChangeExtSpriteA(struct ViewPort *vp, struct ExtSprite *old, struct ExtSprite *new_sprite,
                      const struct TagItem *tags);
LONG ChangeExtSprite(struct ViewPort *vp, struct ExtSprite *old, struct ExtSprite *new_sprite, Tag tag, ...);

/* layers.library */
struct Layer_Info *NewLayerInfo(void);
void DisposeLayerInfo(struct Layer_Info *li);
BOOL InstallLayerInfoHook(struct Layer_Info *li, const struct Hook *hook);
struct Layer *CreateUpfrontHookLayer(struct Layer_Info *li, struct BitMap *bm, LONG x0, LONG y0, LONG x1, LONG y1,
                                     LONG flags, struct Hook *hook, struct BitMap *super);
struct Layer *CreateUpfrontLayer(struct Layer_Info *li, struct BitMap *bm, LONG x0, LONG y0, LONG x1, LONG y1,
                                 LONG flags, struct BitMap *super);
LONG DeleteLayer(LONG dummy, struct Layer *layer);
void LockLayerInfo(struct Layer_Info *li);
void UnlockLayerInfo(struct Layer_Info *li);
void LockLayer(LONG dummy, struct Layer *layer);
void UnlockLayer(struct Layer *layer);
struct Layer *WhichLayer(struct Layer_Info *li, LONG x, LONG y);

/* ---------------------------------------------------------------------------------------------------------------
   intuition: pantallas, ventanas, mensajes */
#define WA_Dummy (TAG_USER + 99)
#define WA_Left (WA_Dummy + 0x01)
#define WA_Top (WA_Dummy + 0x02)
#define WA_Width (WA_Dummy + 0x03)
#define WA_Height (WA_Dummy + 0x04)
#define WA_DetailPen (WA_Dummy + 0x05)
#define WA_BlockPen (WA_Dummy + 0x06)
#define WA_IDCMP (WA_Dummy + 0x07)
#define WA_Flags (WA_Dummy + 0x08)
#define WA_Gadgets (WA_Dummy + 0x09)
#define WA_Checkmark (WA_Dummy + 0x0A)
#define WA_Title (WA_Dummy + 0x0B)
#define WA_ScreenTitle (WA_Dummy + 0x0C)
#define WA_CustomScreen (WA_Dummy + 0x0D)
#define WA_SuperBitMap (WA_Dummy + 0x0E)
#define WA_MinWidth (WA_Dummy + 0x0F)
#define WA_MinHeight (WA_Dummy + 0x10)
#define WA_MaxWidth (WA_Dummy + 0x11)
#define WA_MaxHeight (WA_Dummy + 0x12)
#define WA_InnerWidth (WA_Dummy + 0x13)
#define WA_InnerHeight (WA_Dummy + 0x14)
#define WA_PubScreenName (WA_Dummy + 0x15)
#define WA_PubScreen (WA_Dummy + 0x16)
#define WA_PubScreenFallBack (WA_Dummy + 0x17)
#define WA_WindowName (WA_Dummy + 0x18)
#define WA_Colors (WA_Dummy + 0x19)
#define WA_Zoom (WA_Dummy + 0x1A)
#define WA_MouseQueue (WA_Dummy + 0x1B)
#define WA_BackFill (WA_Dummy + 0x1C)
#define WA_RptQueue (WA_Dummy + 0x1D)
#define WA_SizeGadget (WA_Dummy + 0x1E)
#define WA_DragBar (WA_Dummy + 0x1F)
#define WA_DepthGadget (WA_Dummy + 0x20)
#define WA_CloseGadget (WA_Dummy + 0x21)
#define WA_Backdrop (WA_Dummy + 0x22)
#define WA_ReportMouse (WA_Dummy + 0x23)
#define WA_NoCareRefresh (WA_Dummy + 0x24)
#define WA_Borderless (WA_Dummy + 0x25)
#define WA_Activate (WA_Dummy + 0x26)
#define WA_RMBTrap (WA_Dummy + 0x27)
#define WA_WBenchWindow (WA_Dummy + 0x28)
#define WA_SimpleRefresh (WA_Dummy + 0x29)
#define WA_SmartRefresh (WA_Dummy + 0x2A)
#define WA_SizeBRight (WA_Dummy + 0x2B)
#define WA_SizeBBottom (WA_Dummy + 0x2C)
#define WA_AutoAdjust (WA_Dummy + 0x2D)
#define WA_GimmeZeroZero (WA_Dummy + 0x2E)
#define WA_MenuHelp (WA_Dummy + 0x2F)
#define WA_NewLookMenus (WA_Dummy + 0x30)
#define WA_AmigaKey (WA_Dummy + 0x31)
#define WA_NotifyDepth (WA_Dummy + 0x32)
#define WA_Pointer (WA_Dummy + 0x34)
#define WA_BusyPointer (WA_Dummy + 0x35)
#define WA_PointerDelay (WA_Dummy + 0x36)
#define WA_TabletMessages (WA_Dummy + 0x37)
#define WA_HelpGroup (WA_Dummy + 0x38)
#define WA_HelpGroupWindow (WA_Dummy + 0x39)

#define SA_Dummy (TAG_USER + 32)
#define SA_Left (SA_Dummy + 0x0001)
#define SA_Top (SA_Dummy + 0x0002)
#define SA_Width (SA_Dummy + 0x0003)
#define SA_Height (SA_Dummy + 0x0004)
#define SA_Depth (SA_Dummy + 0x0005)
#define SA_DetailPen (SA_Dummy + 0x0006)
#define SA_BlockPen (SA_Dummy + 0x0007)
#define SA_Title (SA_Dummy + 0x0008)
#define SA_Colors (SA_Dummy + 0x0009)
#define SA_ErrorCode (SA_Dummy + 0x000A)
#define SA_Font (SA_Dummy + 0x000B)
#define SA_SysFont (SA_Dummy + 0x000C)
#define SA_Type (SA_Dummy + 0x000D)
#define SA_BitMap (SA_Dummy + 0x000E)
#define SA_PubName (SA_Dummy + 0x000F)
#define SA_PubSig (SA_Dummy + 0x0010)
#define SA_PubTask (SA_Dummy + 0x0011)
#define SA_DisplayID (SA_Dummy + 0x0012)
#define SA_DClip (SA_Dummy + 0x0013)
#define SA_Overscan (SA_Dummy + 0x0014)
#define SA_ShowTitle (SA_Dummy + 0x0016)
#define SA_Behind (SA_Dummy + 0x0017)
#define SA_Quiet (SA_Dummy + 0x0018)
#define SA_AutoScroll (SA_Dummy + 0x0019)
#define SA_Pens (SA_Dummy + 0x001A)
#define SA_FullPalette (SA_Dummy + 0x001B)
#define SA_ColorMapEntries (SA_Dummy + 0x001C)
#define SA_Parent (SA_Dummy + 0x001D)
#define SA_Draggable (SA_Dummy + 0x001E)
#define SA_Exclusive (SA_Dummy + 0x001F)
#define SA_SharePens (SA_Dummy + 0x0020)
#define SA_BackFill (SA_Dummy + 0x0021)
#define SA_Interleaved (SA_Dummy + 0x0022)
#define SA_Colors32 (SA_Dummy + 0x0023)
#define SA_VideoControl (SA_Dummy + 0x0024)
#define SA_FrontChild (SA_Dummy + 0x0025)
#define SA_BackChild (SA_Dummy + 0x0026)
#define SA_LikeWorkbench (SA_Dummy + 0x0027)
#define SA_MinimizeISG (SA_Dummy + 0x0029)

#define GA_Dummy (TAG_USER + 0x30000)
#define GA_Disabled (GA_Dummy + 14)
#define GA_Immediate (GA_Dummy + 21)
#define GA_RelVerify (GA_Dummy + 22)

#define WFLG_SIZEGADGET 0x00000001
#define WFLG_DRAGBAR 0x00000002
#define WFLG_DEPTHGADGET 0x00000004
#define WFLG_CLOSEGADGET 0x00000008
#define WFLG_SIZEBRIGHT 0x00000010
#define WFLG_SIZEBBOTTOM 0x00000020
#define WFLG_SMART_REFRESH 0x00000000
#define WFLG_SIMPLE_REFRESH 0x00000040
#define WFLG_SUPER_BITMAP 0x00000080
#define WFLG_OTHER_REFRESH 0x000000C0
#define WFLG_BACKDROP 0x00000100
#define WFLG_REPORTMOUSE 0x00000200
#define WFLG_GIMMEZEROZERO 0x00000400
#define WFLG_BORDERLESS 0x00000800
#define WFLG_ACTIVATE 0x00001000
#define WFLG_WINDOWACTIVE 0x00002000
#define WFLG_INREQUEST 0x00004000
#define WFLG_MENUSTATE 0x00008000
#define WFLG_RMBTRAP 0x00010000
#define WFLG_NOCAREREFRESH 0x00020000
#define WFLG_NW_EXTENDED 0x00040000
#define WFLG_NEWLOOKMENUS 0x00200000
#define WFLG_ZOOMED 0x10000000
#define WFLG_HASZOOM 0x20000000
#define WFLG_WBENCHWINDOW 0x02000000

#define IDCMP_SIZEVERIFY 0x00000001
#define IDCMP_NEWSIZE 0x00000002
#define IDCMP_REFRESHWINDOW 0x00000004
#define IDCMP_MOUSEBUTTONS 0x00000008
#define IDCMP_MOUSEMOVE 0x00000010
#define IDCMP_GADGETDOWN 0x00000020
#define IDCMP_GADGETUP 0x00000040
#define IDCMP_REQSET 0x00000080
#define IDCMP_MENUPICK 0x00000100
#define IDCMP_CLOSEWINDOW 0x00000200
#define IDCMP_RAWKEY 0x00000400
#define IDCMP_REQVERIFY 0x00000800
#define IDCMP_REQCLEAR 0x00001000
#define IDCMP_MENUVERIFY 0x00002000
#define IDCMP_NEWPREFS 0x00004000
#define IDCMP_DISKINSERTED 0x00008000
#define IDCMP_DISKREMOVED 0x00010000
#define IDCMP_WBENCHMESSAGE 0x00020000
#define IDCMP_ACTIVEWINDOW 0x00040000
#define IDCMP_INACTIVEWINDOW 0x00080000
#define IDCMP_DELTAMOVE 0x00100000
#define IDCMP_VANILLAKEY 0x00200000
#define IDCMP_INTUITICKS 0x00400000
#define IDCMP_IDCMPUPDATE 0x00800000
#define IDCMP_MENUHELP 0x01000000
#define IDCMP_CHANGEWINDOW 0x02000000
#define IDCMP_GADGETHELP 0x04000000
#define IDCMP_LONELYMESSAGE 0x80000000UL

#define SELECTUP (IECODE_LBUTTON | IECODE_UP_PREFIX)
#define SELECTDOWN (IECODE_LBUTTON)
#define MENUUP (IECODE_RBUTTON | IECODE_UP_PREFIX)
#define MENUDOWN (IECODE_RBUTTON)
#define MIDDLEUP (IECODE_MBUTTON | IECODE_UP_PREFIX)
#define MIDDLEDOWN (IECODE_MBUTTON)

#define WBENCHSCREEN 0x0001
#define PUBLICSCREEN 0x0002
#define CUSTOMSCREEN 0x000F
#define SCREENTYPE 0x000F
#define SHOWTITLE 0x0010
#define BEEPING 0x0020
#define CUSTOMBITMAP 0x0040
#define SCREENBEHIND 0x0080
#define SCREENQUIET 0x0100
#define SCREENHIRES 0x0200
#define OSCAN_TEXT 1
#define OSCAN_STANDARD 2
#define OSCAN_MAX 3
#define OSCAN_VIDEO 4
#define MAXPUBSCREENNAME 139
#define PSNF_PRIVATE 0x0001
#define SB_SCREEN_BITMAP 1
#define SB_COPY_BITMAP 2
#define DETAILPEN 0
#define BLOCKPEN 1
#define TEXTPEN 2
#define SHINEPEN 3
#define SHADOWPEN 4
#define FILLPEN 5
#define FILLTEXTPEN 6
#define BACKGROUNDPEN 7
#define HIGHLIGHTTEXTPEN 8
#define BARDETAILPEN 9
#define BARBLOCKPEN 10
#define BARTRIMPEN 11
#define NUMDRIPENS 12
#define GTYP_SYSGADGET 0x8000
#define GTYP_SYSTYPEMASK 0x00F0
#define GTYP_SIZING 0x0010
#define GTYP_WDRAGGING 0x0020
#define GTYP_WUPFRONT 0x0040
#define GTYP_WDOWNBACK 0x0050
#define GTYP_CLOSE 0x0080
#define GACT_TOPBORDER 0x0040

struct Gadget {
    struct Gadget *NextGadget;
    WORD LeftEdge, TopEdge, Width, Height;
    UWORD Flags, Activation, GadgetType;
    APTR GadgetRender, SelectRender;
    struct IntuiText *GadgetText;
    LONG MutualExclude;
    APTR SpecialInfo;
    UWORD GadgetID;
    APTR UserData;
};
struct Screen {
    struct Screen *NextScreen;
    struct Window *FirstWindow;
    WORD LeftEdge, TopEdge, Width, Height, MouseY, MouseX;
    UWORD Flags;
    STRPTR Title, DefaultTitle;
    BYTE BarHeight, BarVBorder, BarHBorder, MenuVBorder, MenuHBorder;
    BYTE WBorTop, WBorLeft, WBorRight, WBorBottom;
    struct TextAttr *Font;
    struct ViewPort ViewPort;
    struct RastPort RastPort;
    struct BitMap BitMap;
    struct Layer_Info LayerInfo;
    struct Gadget *FirstGadget;
    UBYTE DetailPen, BlockPen;
    UWORD SaveColor0;
    struct Layer *BarLayer;
    UBYTE *ExtData, *UserData;
};
struct Window {
    struct Window *NextWindow;
    WORD LeftEdge, TopEdge, Width, Height, MouseY, MouseX;
    WORD MinWidth, MinHeight;
    UWORD MaxWidth, MaxHeight;
    ULONG Flags;
    struct Menu *MenuStrip;
    STRPTR Title;
    struct Requester *FirstRequest, *DMRequest;
    WORD ReqCount;
    struct Screen *WScreen;
    struct RastPort *RPort;
    BYTE BorderLeft, BorderTop, BorderRight, BorderBottom;
    struct RastPort *BorderRPort;
    struct Gadget *FirstGadget;
    struct Window *Parent, *Descendant;
    UWORD *Pointer;
    BYTE PtrHeight, PtrWidth, XOffset, YOffset;
    ULONG IDCMPFlags;
    struct MsgPort *UserPort, *WindowPort;
    struct IntuiMessage *MessageKey;
    UBYTE DetailPen, BlockPen;
    struct Image *CheckMark;
    STRPTR ScreenTitle;
    WORD GZZMouseX, GZZMouseY, GZZWidth, GZZHeight;
    UBYTE *ExtData;
    BYTE *UserData;
    struct Layer *WLayer;
    struct TextFont *IFont;
    ULONG MoreFlags;
};
struct IntuiMessage {
    struct Message ExecMessage;
    ULONG Class;
    UWORD Code, Qualifier;
    APTR IAddress;
    WORD MouseX, MouseY;
    ULONG Seconds, Micros;
    struct Window *IDCMPWindow;
    struct IntuiMessage *SpecialLink;
};
struct DrawInfo {
    UWORD dri_Version, dri_NumPens;
    UWORD *dri_Pens;
    struct TextFont *dri_Font;
    UWORD dri_Depth;
    struct { UWORD X, Y; } dri_Resolution;
    ULONG dri_Flags;
    struct Image *dri_CheckMark, *dri_AmigaKey;
    struct Screen *dri_Screen;
    ULONG dri_Reserved[4];
};
struct PubScreenNode {
    struct Node psn_Node;
    struct Screen *psn_Screen;
    UWORD psn_Flags;
    WORD psn_Size, psn_VisitorCount;
    struct Task *psn_SigTask;
    UBYTE psn_SigBit;
};
struct DBufInfo { APTR dbi_Link1; ULONG dbi_Count1; struct Message dbi_SafeMessage; APTR dbi_UserData1;
                  APTR dbi_Link2; ULONG dbi_Count2; struct Message dbi_DispMessage; APTR dbi_UserData2; };
struct ScreenBuffer { struct BitMap *sb_BitMap; struct DBufInfo *sb_DBufInfo; };
struct IntuitionBase {
    struct Library LibNode;
    struct View ViewLord;
    struct Window *ActiveWindow;
    struct Screen *ActiveScreen, *FirstScreen;
};

struct Window *OpenWindowTagList(const void *nw, const struct TagItem *tags);
struct Window *OpenWindowTags(const void *nw, ...);
void CloseWindow(struct Window *win);
struct Screen *LockPubScreen(CONST_STRPTR name);
void UnlockPubScreen(CONST_STRPTR name, struct Screen *screen);
struct List *LockPubScreenList(void);
void UnlockPubScreenList(void);
STRPTR GetDefaultPubScreen(STRPTR name);
void SetDefaultPubScreen(CONST_STRPTR name);
UWORD PubScreenStatus(struct Screen *screen, ULONG flags);
struct Screen *OpenScreenTagList(const void *ns, const struct TagItem *tags);
struct Screen *OpenScreenTags(const void *ns, ...);
BOOL CloseScreen(struct Screen *screen);
void ShowTitle(struct Screen *screen, LONG show);
void ScreenToFront(struct Screen *screen);
void ScreenToBack(struct Screen *screen);
void MakeScreen(struct Screen *screen);
void RethinkDisplay(void);
struct DrawInfo *GetScreenDrawInfo(struct Screen *screen);
void FreeScreenDrawInfo(struct Screen *screen, struct DrawInfo *dri);
struct ScreenBuffer *AllocScreenBuffer(struct Screen *screen, struct BitMap *bm, ULONG flags);
void FreeScreenBuffer(struct Screen *screen, struct ScreenBuffer *sb);
ULONG ChangeScreenBuffer(struct Screen *screen, struct ScreenBuffer *sb);
void SetWindowTitles(struct Window *win, CONST_STRPTR title, CONST_STRPTR screen_title);
void WindowToFront(struct Window *win);
void WindowToBack(struct Window *win);
void ActivateWindow(struct Window *win);
void ChangeWindowBox(struct Window *win, LONG left, LONG top, LONG width, LONG height);
void MoveWindow(struct Window *win, LONG dx, LONG dy);
void SizeWindow(struct Window *win, LONG dx, LONG dy);
void ZipWindow(struct Window *win);
BOOL ModifyIDCMP(struct Window *win, ULONG flags);
void SetPointer(struct Window *win, UWORD *data, LONG height, LONG width, LONG xoff, LONG yoff);
void ClearPointer(struct Window *win);
void SetWindowPointerA(struct Window *win, const struct TagItem *tags);
void SetWindowPointer(struct Window *win, Tag tag, ...);
ULONG LockIBase(ULONG dummy);
void UnlockIBase(ULONG lock);
void DisplayBeep(struct Screen *screen);
void CurrentTime(ULONG *seconds, ULONG *micros);
BOOL DoubleClick(ULONG s1, ULONG m1, ULONG s2, ULONG m2);

/* ---------------------------------------------------------------------------------------------------------------
   entrada: eventos del teclado y del ratón, keymap.library */
#define IECLASS_NULL 0x00
#define IECLASS_RAWKEY 0x01
#define IECLASS_RAWMOUSE 0x02
#define IECLASS_EVENT 0x03
#define IECLASS_POINTERPOS 0x04
#define IECLASS_TIMER 0x06
#define IECLASS_NEWPOINTERPOS 0x13
#define IESUBCLASS_COMPATIBLE 0x00
#define IESUBCLASS_PIXEL 0x01
#define IESUBCLASS_TABLET 0x02
#define IECODE_UP_PREFIX 0x80
#define IECODE_KEY_CODE_FIRST 0x00
#define IECODE_KEY_CODE_LAST 0x77
#define IECODE_LBUTTON 0x68
#define IECODE_RBUTTON 0x69
#define IECODE_MBUTTON 0x6A
#define IECODE_NOBUTTON 0xFF
#define IEQUALIFIER_LSHIFT 0x0001
#define IEQUALIFIER_RSHIFT 0x0002
#define IEQUALIFIER_CAPSLOCK 0x0004
#define IEQUALIFIER_CONTROL 0x0008
#define IEQUALIFIER_LALT 0x0010
#define IEQUALIFIER_RALT 0x0020
#define IEQUALIFIER_LCOMMAND 0x0040
#define IEQUALIFIER_RCOMMAND 0x0080
#define IEQUALIFIER_NUMERICPAD 0x0100
#define IEQUALIFIER_REPEAT 0x0200
#define IEQUALIFIER_INTERRUPT 0x0400
#define IEQUALIFIER_MULTIBROADCAST 0x0800
#define IEQUALIFIER_MIDBUTTON 0x1000
#define IEQUALIFIER_RBUTTON 0x2000
#define IEQUALIFIER_LEFTBUTTON 0x4000
#define IEQUALIFIER_RELATIVEMOUSE 0x8000
struct InputEvent {
    struct InputEvent *ie_NextEvent;
    UBYTE ie_Class, ie_SubClass;
    UWORD ie_Code, ie_Qualifier;
    union {
        struct { WORD ie_x, ie_y; } ie_xy;
        APTR ie_addr;
        struct { UBYTE ie_prev1DownCode, ie_prev1DownQual, ie_prev2DownCode, ie_prev2DownQual; } ie_dead;
    } ie_position;
    struct { ULONG tv_secs, tv_micro; } ie_TimeStamp;
};
#define ie_X ie_position.ie_xy.ie_x
#define ie_Y ie_position.ie_xy.ie_y
#define ie_EventAddress ie_position.ie_addr
#define ie_Prev1DownCode ie_position.ie_dead.ie_prev1DownCode
#define ie_Prev1DownQual ie_position.ie_dead.ie_prev1DownQual
#define ie_Prev2DownCode ie_position.ie_dead.ie_prev2DownCode
#define ie_Prev2DownQual ie_position.ie_dead.ie_prev2DownQual
struct IEPointerPixel {
    struct Screen *iepp_Screen;
    struct { WORD X, Y; } iepp_Position;
};
WORD MapRawKey(const struct InputEvent *ie, STRPTR buf, LONG len, const void *keymap);
LONG MapANSI(CONST_STRPTR s, LONG n, STRPTR buf, LONG len, const void *keymap);
UWORD PeekQualifier(void);

/* ---------------------------------------------------------------------------------------------------------------
   diskfont y datatypes: no hay (dan NULL); cybergraphics, sobre los bitmaps de color directo (amiga_gui.c) */
struct TextFont *OpenDiskFont(struct TextAttr *ta);

#define CYBRMATTR_XMOD 0x80000001UL
#define CYBRMATTR_BPPIX 0x80000002UL
#define CYBRMATTR_DISPADR 0x80000003UL
#define CYBRMATTR_PIXFMT 0x80000004UL
#define CYBRMATTR_WIDTH 0x80000005UL
#define CYBRMATTR_HEIGHT 0x80000006UL
#define CYBRMATTR_DEPTH 0x80000007UL
#define CYBRMATTR_ISCYBERGFX 0x80000008UL
#define CYBRMATTR_ISLINEARMEM 0x80000009UL
#define RECTFMT_RGB 0
#define RECTFMT_RGBA 1
#define RECTFMT_ARGB 2
#define RECTFMT_LUT8 3
#define RECTFMT_GREY8 4
#ifndef RECTFMT_RAW
#define RECTFMT_RAW 5UL
#endif
extern struct Library *CyberGfxBase;
ULONG GetCyberMapAttr(struct BitMap *bm, ULONG attr);
#define CYBRBIDTG_Depth 0x80050000UL
#define CYBRBIDTG_NominalWidth 0x80050001UL
#define CYBRBIDTG_NominalHeight 0x80050002UL
#define CYBRBIDTG_MonitorID 0x80050003UL
#define CYBRBIDTG_BoardName 0x80050005UL
ULONG BestCModeIDTagList(const struct TagItem *tags);
ULONG *dash_gui_frente_rgb(LONG *w, LONG *h);   /* (screen_save_png: la ventana de delante en 0xRRGGBB; malloc) */     /* (no hay modos de pantalla: INVALID_ID, como BestModeID) */
ULONG ReadRGBPixel(struct RastPort *rp, UWORD x, UWORD y);
LONG WriteRGBPixel(struct RastPort *rp, UWORD x, UWORD y, ULONG argb);
ULONG ReadPixelArray(APTR dst, UWORD dx, UWORD dy, UWORD dmod, struct RastPort *rp, UWORD sx, UWORD sy, UWORD w,
                     UWORD h, UBYTE fmt);
ULONG WritePixelArray(APTR src, UWORD sx, UWORD sy, UWORD smod, struct RastPort *rp, UWORD dx, UWORD dy, UWORD w,
                      UWORD h, UBYTE fmt);
ULONG FillPixelArray(struct RastPort *rp, UWORD x, UWORD y, UWORD w, UWORD h, ULONG argb);
ULONG ScalePixelArray(APTR src, UWORD sw, UWORD sh, UWORD smod, struct RastPort *rp, UWORD dx, UWORD dy, UWORD dw,
                      UWORD dh, UBYTE fmt);

#define DTA_Dummy (TAG_USER + 0x1000)
#define DTA_GroupID (DTA_Dummy + 31)
#define DTA_SourceType (DTA_Dummy + 101)
#define DTA_NominalVert (DTA_Dummy + 124)
#define DTA_NominalHoriz (DTA_Dummy + 125)
#define PDTA_BitMapHeader (DTA_Dummy + 201)
#define PDTA_BitMap (DTA_Dummy + 202)
#define PDTA_ColorRegisters (DTA_Dummy + 203)
#define PDTA_CRegs (DTA_Dummy + 204)
#define PDTA_NumColors (DTA_Dummy + 208)
#define PDTA_Remap (DTA_Dummy + 211)
#define PDTA_Screen (DTA_Dummy + 212)
#define PDTA_FreeSourceBitMap (DTA_Dummy + 213)
#define PDTA_DestBitMap (DTA_Dummy + 215)
#define PDTA_SourceMode (DTA_Dummy + 250)
#define PDTA_DestMode (DTA_Dummy + 251)
#define PDTA_UseFriendBitMap (DTA_Dummy + 255)
#define PDTA_MaskPlane (DTA_Dummy + 258)
#define PMODE_V42 0
#define PMODE_V43 1
#define DTST_RAM 1
#define DTST_FILE 2
#define DTST_CLIPBOARD 3
#define DTST_MEMORY 4
#define DTM_Dummy 0x600
#define DTM_PROCLAYOUT 0x602
#define PDTM_Dummy (DTM_Dummy + 0x60)
#define PDTM_WRITEPIXELARRAY (PDTM_Dummy + 0)
#define PDTM_READPIXELARRAY (PDTM_Dummy + 1)
#define PBPAFMT_RGB 0
#define PBPAFMT_RGBA 1
#define PBPAFMT_ARGB 2
#define PBPAFMT_LUT8 3
#define PBPAFMT_GREY8 4
#define MAKE_ID(a, b, c, d) ((ULONG)(a) << 24 | (ULONG)(b) << 16 | (ULONG)(c) << 8 | (ULONG)(d))
#define GID_PICTURE MAKE_ID('p', 'i', 'c', 't')
struct BitMapHeader {
    UWORD bmh_Width, bmh_Height;
    WORD bmh_Left, bmh_Top;
    UBYTE bmh_Depth, bmh_Masking, bmh_Compression, bmh_Pad;
    UWORD bmh_Transparent;
    UBYTE bmh_XAspect, bmh_YAspect;
    WORD bmh_PageWidth, bmh_PageHeight;
};
Object *NewDTObjectA(APTR name, const struct TagItem *tags);
Object *NewDTObject(APTR name, ...);
void DisposeDTObject(Object *o);
ULONG GetDTAttrsA(Object *o, const struct TagItem *tags);
ULONG GetDTAttrs(Object *o, ...);
ULONG SetDTAttrsA(Object *o, struct Window *win, struct Requester *req, const struct TagItem *tags);
ULONG SetDTAttrs(Object *o, struct Window *win, struct Requester *req, ...);
IPTR DoDTMethodA(Object *o, struct Window *win, struct Requester *req, APTR msg);
IPTR DoDTMethod(Object *o, struct Window *win, struct Requester *req, ...);
IPTR DoMethodA(Object *o, APTR msg);
IPTR DoMethod(Object *o, ...);

/* ---------------------------------------------------------------------------------------------------------------
   el chipset (hardware/custom.h, intbits.h, dmabits.h): declarado, sin hacer */
#define INTB_VERTB 5
#define INTF_VERTB (1 << 5)
#define DMAF_SETCLR 0x8000
#define DMAF_BLTDONE 0x4000
#define DMAF_BLITHOG 0x0400
#define DMAF_MASTER 0x0200
#define DMAF_RASTER 0x0100
#define DMAF_COPPER 0x0080
#define DMAF_BLITTER 0x0040
#define DMAF_SPRITE 0x0020
struct Custom {
    UWORD bltddat, dmaconr, vposr, vhposr, dskdatr, joy0dat, joy1dat, clxdat, adkconr, pot0dat, pot1dat, potinp;
    UWORD serdatr, dskbytr, intenar, intreqr;
    UWORD copcon, potgo, joytest;
    UWORD bltcon0, bltcon1, bltafwm, bltalwm;
    APTR bltcpt, bltbpt, bltapt, bltdpt;
    UWORD bltsize, bltcmod, bltbmod, bltamod, bltdmod, bltcdat, bltbdat, bltadat;
    ULONG cop1lc, cop2lc;
    UWORD copjmp1, copjmp2, diwstrt, diwstop, ddfstrt, ddfstop, dmacon, clxcon, intena, intreq, adkcon;
    APTR bplpt[8];
    UWORD bplcon0, bplcon1, bplcon2, bplcon3, bpl1mod, bpl2mod, bplcon4, clxcon2;
    UWORD bpldat[8];
    APTR sprpt[8];
    struct { UWORD pos, ctl, dataa, datab; } spr[8];
    UWORD color[32];
    UWORD beamcon0, diwhigh, fmode;
};
extern volatile struct Custom custom;

/* gadtools.library y los gadgets y menús de intuition (fase E8) */
#include "amiga_gadtools.h"

#endif
