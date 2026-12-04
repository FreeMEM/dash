/* Dash en un escritorio (Dash 3.0, fase E8; docs/DASH3_LOOP.md): gadtools.library y la parte de intuition.library que
   tocan los gadgets y los menús, imitadas en amiga_gadtools.c para que GADTOOLS_RUNTIME, MENU_RUNTIME y
   GADGET_RUNTIME de compiler/codegen.py valgan sin cambios. La incluye amiga_gui.h (al final), así que el C del
   programa la ve sin más.

   Como amiga_gui.h: de 64 bits, con los campos que tocan los runtimes con su nombre y su tipo y los valores de las
   constantes del NDK 3.x. Lo que hay detrás de cada gadget o menú (su dibujo y su manejo) es de un "motor"
   (amiga_motor.h): hoy el que los dibuja como GadTools de Workbench 3.1 en el búfer de la ventana. */
#ifndef DASH_AMIGA_GADTOOLS_H
#define DASH_AMIGA_GADTOOLS_H

/* ---------------------------------------------------------------------------------------------------------------
   intuition: gadgets */
#define GFLG_GADGHIGHBITS 0x0003
#define GFLG_GADGHCOMP 0x0000
#define GFLG_GADGHBOX 0x0001
#define GFLG_GADGHIMAGE 0x0002
#define GFLG_GADGHNONE 0x0003
#define GFLG_GADGIMAGE 0x0004
#define GFLG_RELBOTTOM 0x0008
#define GFLG_RELRIGHT 0x0010
#define GFLG_RELWIDTH 0x0020
#define GFLG_RELHEIGHT 0x0040
#define GFLG_SELECTED 0x0080
#define GFLG_DISABLED 0x0100
#define GFLG_TABCYCLE 0x0200
#define GFLG_STRINGEXTEND 0x0400
#define GFLG_IMAGEDISABLE 0x0800
#define GFLG_LABELITEXT 0x0000
#define GFLG_LABELSTRING 0x1000
#define GFLG_LABELIMAGE 0x2000
#define GFLG_LABELMASK 0x3000
#define GFLG_RELSPECIAL 0x4000
#define GFLG_EXTENDED 0x8000
#define GACT_RELVERIFY 0x0001
#define GACT_IMMEDIATE 0x0002
#define GACT_ENDGADGET 0x0004
#define GACT_FOLLOWMOUSE 0x0008
#define GACT_RIGHTBORDER 0x0010
#define GACT_LEFTBORDER 0x0020
#define GACT_BOTTOMBORDER 0x0080
#define GACT_TOGGLESELECT 0x0100
#define GACT_STRINGLEFT 0x0000
#define GACT_STRINGCENTER 0x0200
#define GACT_STRINGRIGHT 0x0400
#define GACT_LONGINT 0x0800
#define GACT_ALTKEYMAP 0x1000
#define GACT_BOOLEXTEND 0x2000
#define GACT_STRINGEXTEND 0x2000
#define GACT_ACTIVEGADGET 0x4000
#define GACT_BORDERSNIFF 0x8000
#define GTYP_GADGETTYPE 0xFC00
#define GTYP_SCRGADGET 0x4000
#define GTYP_GZZGADGET 0x2000
#define GTYP_REQGADGET 0x1000
#define GTYP_BOOLGADGET 0x0001
#define GTYP_GADGET0002 0x0002
#define GTYP_PROPGADGET 0x0003
#define GTYP_STRGADGET 0x0004
#define GTYP_CUSTOMGADGET 0x0005
#define GTYP_GTYPEMASK 0x0007

#define GA_Left (GA_Dummy + 1)
#define GA_RelRight (GA_Dummy + 2)
#define GA_Top (GA_Dummy + 3)
#define GA_RelBottom (GA_Dummy + 4)
#define GA_Width (GA_Dummy + 5)
#define GA_RelWidth (GA_Dummy + 6)
#define GA_Height (GA_Dummy + 7)
#define GA_RelHeight (GA_Dummy + 8)
#define GA_Text (GA_Dummy + 9)
#define GA_Image (GA_Dummy + 10)
#define GA_Border (GA_Dummy + 11)
#define GA_SelectRender (GA_Dummy + 12)
#define GA_Highlight (GA_Dummy + 13)
#define GA_GZZGadget (GA_Dummy + 15)
#define GA_ID (GA_Dummy + 16)
#define GA_UserData (GA_Dummy + 17)
#define GA_SpecialInfo (GA_Dummy + 18)
#define GA_Selected (GA_Dummy + 19)
#define GA_EndGadget (GA_Dummy + 20)
#define GA_FollowMouse (GA_Dummy + 23)
#define GA_RightBorder (GA_Dummy + 24)
#define GA_LeftBorder (GA_Dummy + 25)
#define GA_TopBorder (GA_Dummy + 26)
#define GA_BottomBorder (GA_Dummy + 27)
#define GA_ToggleSelect (GA_Dummy + 28)
#define GA_TabCycle (GA_Dummy + 36)

struct IntuiText {
    UBYTE FrontPen, BackPen;
    UBYTE DrawMode;
    WORD LeftEdge, TopEdge;
    struct TextAttr *ITextFont;
    UBYTE *IText;
    struct IntuiText *NextText;
};
struct Image {
    WORD LeftEdge, TopEdge, Width, Height, Depth;
    UWORD *ImageData;
    UBYTE PlanePick, PlaneOnOff;
    struct Image *NextImage;
};
struct Border {
    WORD LeftEdge, TopEdge;
    UBYTE FrontPen, BackPen, DrawMode;
    BYTE Count;
    WORD *XY;
    struct Border *NextBorder;
};
struct StringInfo {
    UBYTE *Buffer, *UndoBuffer;
    WORD BufferPos, MaxChars, DispPos, UndoPos, NumChars, DispCount, CLeft, CTop;
    struct StringExtend *Extension;
    LONG LongInt;
    struct KeyMap *AltKeyMap;
};
struct PropInfo {
    UWORD Flags, HorizPot, VertPot, HorizBody, VertBody, CWidth, CHeight, HPotRes, VPotRes, LeftBorder, TopBorder;
};
#define AUTOKNOB 0x0001
#define FREEHORIZ 0x0002
#define FREEVERT 0x0004
#define PROPBORDERLESS 0x0008
#define KNOBHIT 0x0100
#define PROPNEWLOOK 0x0010
#define MAXBODY 0xFFFF
#define MAXPOT 0xFFFF

/* ---------------------------------------------------------------------------------------------------------------
   intuition: menús */
struct Menu {
    struct Menu *NextMenu;
    WORD LeftEdge, TopEdge, Width, Height;
    UWORD Flags;
    BYTE *MenuName;
    struct MenuItem *FirstItem;
    WORD JazzX, JazzY, BeatX, BeatY;
};
#define MENUENABLED 0x0001
#define MIDRAWN 0x0100
struct MenuItem {
    struct MenuItem *NextItem;
    WORD LeftEdge, TopEdge, Width, Height;
    UWORD Flags;
    LONG MutualExclude;
    APTR ItemFill, SelectFill;
    BYTE Command;
    struct MenuItem *SubItem;
    UWORD NextSelect;
};
#define CHECKIT 0x0001
#define ITEMTEXT 0x0002
#define COMMSEQ 0x0004
#define MENUTOGGLE 0x0008
#define ITEMENABLED 0x0010
#define HIGHFLAGS 0x00C0
#define HIGHIMAGE 0x0000
#define HIGHCOMP 0x0040
#define HIGHBOX 0x0080
#define HIGHNONE 0x00C0
#define CHECKED 0x0100
#define ISDRAWN 0x1000
#define HIGHITEM 0x2000
#define MENUTOGGLED 0x4000
#define CHECKWIDTH 19
#define COMMWIDTH 27
#define LOWCHECKWIDTH 13
#define LOWCOMMWIDTH 16
#define NOMENU 0x001F
#define NOITEM 0x003F
#define NOSUB 0x001F
#define MENUNULL 0xFFFF
#define MENUNUM(n) ((n) & 0x1F)
#define ITEMNUM(n) (((n) >> 5) & 0x003F)
#define SUBNUM(n) (((n) >> 11) & 0x001F)
#define SHIFTMENU(n) ((n) & 0x1F)
#define SHIFTITEM(n) (((n) & 0x3F) << 5)
#define SHIFTSUB(n) (((n) & 0x1F) << 11)
#define FULLMENUNUM(menu, item, sub) (SHIFTSUB(sub) | SHIFTITEM(item) | SHIFTMENU(menu))

UWORD AddGadget(struct Window *win, struct Gadget *gad, ULONG pos);
UWORD RemoveGadget(struct Window *win, struct Gadget *gad);
UWORD AddGList(struct Window *win, struct Gadget *gad, ULONG pos, LONG num, struct Requester *req);
UWORD RemoveGList(struct Window *win, struct Gadget *gad, LONG num);
void RefreshGList(struct Gadget *gad, struct Window *win, struct Requester *req, LONG num);
void RefreshGadgets(struct Gadget *gad, struct Window *win, struct Requester *req);
void OnGadget(struct Gadget *gad, struct Window *win, struct Requester *req);
void OffGadget(struct Gadget *gad, struct Window *win, struct Requester *req);
BOOL ActivateGadget(struct Gadget *gad, struct Window *win, struct Requester *req);
BOOL SetMenuStrip(struct Window *win, struct Menu *menu);
BOOL ResetMenuStrip(struct Window *win, struct Menu *menu);
void ClearMenuStrip(struct Window *win);
struct MenuItem *ItemAddress(struct Menu *menu, ULONG number);
void OnMenu(struct Window *win, ULONG number);
void OffMenu(struct Window *win, ULONG number);
void BeginRefresh(struct Window *win);
void EndRefresh(struct Window *win, LONG complete);
void PrintIText(struct RastPort *rp, struct IntuiText *it, LONG left, LONG top);
LONG IntuiTextLength(struct IntuiText *it);
void DrawBorder(struct RastPort *rp, struct Border *b, LONG left, LONG top);

/* ---------------------------------------------------------------------------------------------------------------
   gadtools.library */
#define GENERIC_KIND 0
#define BUTTON_KIND 1
#define CHECKBOX_KIND 2
#define INTEGER_KIND 3
#define LISTVIEW_KIND 4
#define MX_KIND 5
#define NUMBER_KIND 6
#define CYCLE_KIND 7
#define PALETTE_KIND 8
#define SCROLLER_KIND 9
#define SLIDER_KIND 11
#define STRING_KIND 12
#define TEXT_KIND 13
#define NUM_KINDS 14

#define ARROWIDCMP (IDCMP_GADGETUP | IDCMP_GADGETDOWN | IDCMP_INTUITICKS | IDCMP_MOUSEBUTTONS)
#define BUTTONIDCMP IDCMP_GADGETUP
#define CHECKBOXIDCMP IDCMP_GADGETUP
#define INTEGERIDCMP IDCMP_GADGETUP
#define LISTVIEWIDCMP (IDCMP_GADGETUP | IDCMP_GADGETDOWN | IDCMP_MOUSEMOVE | ARROWIDCMP)
#define MXIDCMP IDCMP_GADGETDOWN
#define NUMBERIDCMP 0
#define CYCLEIDCMP IDCMP_GADGETUP
#define PALETTEIDCMP IDCMP_GADGETUP
#define SCROLLERIDCMP (IDCMP_GADGETUP | IDCMP_GADGETDOWN | IDCMP_MOUSEMOVE)
#define SLIDERIDCMP (IDCMP_GADGETUP | IDCMP_GADGETDOWN | IDCMP_MOUSEMOVE)
#define STRINGIDCMP IDCMP_GADGETUP
#define TEXTIDCMP 0

struct NewGadget {
    WORD ng_LeftEdge, ng_TopEdge;
    WORD ng_Width, ng_Height;
    UBYTE *ng_GadgetText;
    struct TextAttr *ng_TextAttr;
    UWORD ng_GadgetID;
    ULONG ng_Flags;
    APTR ng_VisualInfo;
    APTR ng_UserData;
};
#define PLACETEXT_LEFT 0x0001
#define PLACETEXT_RIGHT 0x0002
#define PLACETEXT_ABOVE 0x0004
#define PLACETEXT_BELOW 0x0008
#define PLACETEXT_IN 0x0010
#define NG_HIGHLABEL 0x0020

struct NewMenu {
    UBYTE nm_Type;
    STRPTR nm_Label;
    STRPTR nm_CommKey;
    UWORD nm_Flags;
    LONG nm_MutualExclude;
    APTR nm_UserData;
};
#define NM_TITLE 1
#define NM_ITEM 2
#define NM_SUB 3
#define NM_END 0
#define MENU_IMAGE 128
#define IM_ITEM (NM_ITEM | MENU_IMAGE)
#define IM_SUB (NM_SUB | MENU_IMAGE)
#define NM_BARLABEL ((STRPTR)-1)
#define NM_MENUDISABLED MENUENABLED
#define NM_ITEMDISABLED ITEMENABLED
#define NM_COMMANDSTRING COMMSEQ
#define NM_FLAGMASK (~(COMMSEQ | ITEMTEXT | HIGHFLAGS))
#define NM_FLAGMASK_V39 (~(ITEMTEXT | HIGHFLAGS))
/* el dato del programa, justo detrás de la Menu o MenuItem (como en GadTools) */
#define GTMENU_USERDATA(menu) ((IPTR)*((APTR *)(((struct Menu *)(menu)) + 1)))
#define GTMENUITEM_USERDATA(item) ((IPTR)*((APTR *)(((struct MenuItem *)(item)) + 1)))
#define GTMENU_TRIMMED 0x00000001
#define GTMENU_INVALID 0x00000002
#define GTMENU_NOMEM 0x00000003

#define GT_TagBase (TAG_USER + 0x80000)
#define GTVI_NewWindow (GT_TagBase + 1)
#define GTVI_NWTags (GT_TagBase + 2)
#define GTCB_Checked (GT_TagBase + 4)
#define GTLV_Top (GT_TagBase + 5)
#define GTLV_Labels (GT_TagBase + 6)
#define GTLV_ReadOnly (GT_TagBase + 7)
#define GTLV_ScrollWidth (GT_TagBase + 8)
#define GTMX_Labels (GT_TagBase + 9)
#define GTMX_Active (GT_TagBase + 10)
#define GTTX_Text (GT_TagBase + 11)
#define GTTX_CopyText (GT_TagBase + 12)
#define GTNM_Number (GT_TagBase + 13)
#define GTCY_Labels (GT_TagBase + 14)
#define GTCY_Active (GT_TagBase + 15)
#define GTPA_Depth (GT_TagBase + 16)
#define GTPA_Color (GT_TagBase + 17)
#define GTPA_ColorOffset (GT_TagBase + 18)
#define GTPA_IndicatorWidth (GT_TagBase + 19)
#define GTPA_IndicatorHeight (GT_TagBase + 20)
#define GTSC_Top (GT_TagBase + 21)
#define GTSC_Total (GT_TagBase + 22)
#define GTSC_Visible (GT_TagBase + 23)
#define GTSC_Overlap (GT_TagBase + 24)
#define GTSL_Min (GT_TagBase + 38)
#define GTSL_Max (GT_TagBase + 39)
#define GTSL_Level (GT_TagBase + 40)
#define GTSL_MaxLevelLen (GT_TagBase + 41)
#define GTSL_LevelFormat (GT_TagBase + 42)
#define GTSL_LevelPlace (GT_TagBase + 43)
#define GTSL_DispFunc (GT_TagBase + 44)
#define GTST_String (GT_TagBase + 45)
#define GTST_MaxChars (GT_TagBase + 46)
#define GTIN_Number (GT_TagBase + 47)
#define GTIN_MaxChars (GT_TagBase + 48)
#define GTMN_TextAttr (GT_TagBase + 49)
#define GTMN_FrontPen (GT_TagBase + 50)
#define GTBB_Recessed (GT_TagBase + 51)
#define GT_VisualInfo (GT_TagBase + 52)
#define GTLV_ShowSelected (GT_TagBase + 53)
#define GTLV_Selected (GT_TagBase + 54)
#define GTST_EditHook (GT_TagBase + 55)
#define GTIN_EditHook GTST_EditHook
#define GTTX_Border (GT_TagBase + 57)
#define GTNM_Border (GT_TagBase + 58)
#define GTSC_Arrows (GT_TagBase + 59)
#define GTMN_Menu (GT_TagBase + 60)
#define GTMX_Spacing (GT_TagBase + 61)
#define GTMN_FullMenu (GT_TagBase + 62)
#define GTMN_SecondaryError (GT_TagBase + 63)
#define GT_Underscore (GT_TagBase + 64)
#define GTMN_Checkmark (GT_TagBase + 65)
#define GTMN_AmigaKey (GT_TagBase + 66)
#define GTMN_NewLookMenus (GT_TagBase + 67)
#define GTCB_Scaled (GT_TagBase + 68)
#define GTMX_Scaled (GT_TagBase + 69)
#define GTPA_NumColors (GT_TagBase + 70)
#define GTMX_TitlePlace (GT_TagBase + 71)
#define GTTX_FrontPen (GT_TagBase + 72)
#define GTTX_BackPen (GT_TagBase + 73)
#define GTTX_Justification (GT_TagBase + 74)
#define GTNM_FrontPen (GT_TagBase + 72)
#define GTNM_BackPen (GT_TagBase + 73)
#define GTNM_Justification (GT_TagBase + 74)
#define GTNM_Format (GT_TagBase + 75)
#define GTNM_MaxNumberLen (GT_TagBase + 76)
#define GTBB_FrameType (GT_TagBase + 77)
#define GTLV_MakeVisible (GT_TagBase + 78)
#define GTLV_ItemHeight (GT_TagBase + 79)
#define GTSL_MaxPixelLen (GT_TagBase + 80)
#define GTSL_Justification (GT_TagBase + 81)
#define GTPA_ColorTable (GT_TagBase + 82)
#define GTLV_CallBack (GT_TagBase + 83)
#define GTLV_MaxPen (GT_TagBase + 84)
#define GTTX_Clipped (GT_TagBase + 85)
#define GTNM_Clipped (GT_TagBase + 85)
#define GTJ_LEFT 0
#define GTJ_RIGHT 1
#define GTJ_CENTER 2
#define BBFT_BUTTON 1
#define BBFT_RIDGE 2
#define BBFT_ICONDROPBOX 3
#define INTERWIDTH 8
#define INTERHEIGHT 4
#ifndef CHECKBOXWIDTH
#define CHECKBOXWIDTH 26
#define CHECKBOXHEIGHT 11
#endif
#ifndef MXWIDTH
#define MXWIDTH 17
#define MXHEIGHT 9
#endif

struct Gadget *CreateContext(struct Gadget **glistptr);
struct Gadget *CreateGadgetA(ULONG kind, struct Gadget *gad, struct NewGadget *ng, const struct TagItem *tags);
struct Gadget *CreateGadget(ULONG kind, struct Gadget *gad, struct NewGadget *ng, Tag tag, ...);
void FreeGadgets(struct Gadget *gad);
void GT_SetGadgetAttrsA(struct Gadget *gad, struct Window *win, struct Requester *req, const struct TagItem *tags);
void GT_SetGadgetAttrs(struct Gadget *gad, struct Window *win, struct Requester *req, Tag tag, ...);
LONG GT_GetGadgetAttrsA(struct Gadget *gad, struct Window *win, struct Requester *req, const struct TagItem *tags);
LONG GT_GetGadgetAttrs(struct Gadget *gad, struct Window *win, struct Requester *req, Tag tag, ...);
struct Menu *CreateMenusA(const struct NewMenu *nm, const struct TagItem *tags);
struct Menu *CreateMenus(const struct NewMenu *nm, Tag tag, ...);
void FreeMenus(struct Menu *menu);
BOOL LayoutMenuItemsA(struct MenuItem *item, APTR vi, const struct TagItem *tags);
BOOL LayoutMenuItems(struct MenuItem *item, APTR vi, Tag tag, ...);
BOOL LayoutMenusA(struct Menu *menu, APTR vi, const struct TagItem *tags);
BOOL LayoutMenus(struct Menu *menu, APTR vi, Tag tag, ...);
struct IntuiMessage *GT_GetIMsg(struct MsgPort *port);
void GT_ReplyIMsg(struct IntuiMessage *imsg);
struct IntuiMessage *GT_FilterIMsg(const struct IntuiMessage *imsg);
struct IntuiMessage *GT_PostFilterIMsg(struct IntuiMessage *imsg);
void GT_RefreshWindow(struct Window *win, struct Requester *req);
void GT_BeginRefresh(struct Window *win);
void GT_EndRefresh(struct Window *win, LONG complete);
void DrawBevelBoxA(struct RastPort *rp, LONG left, LONG top, LONG width, LONG height, const struct TagItem *tags);
void DrawBevelBox(struct RastPort *rp, LONG left, LONG top, LONG width, LONG height, Tag tag, ...);
APTR GetVisualInfoA(struct Screen *screen, const struct TagItem *tags);
APTR GetVisualInfo(struct Screen *screen, Tag tag, ...);
void FreeVisualInfo(APTR vi);

#endif
