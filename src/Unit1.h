//---------------------------------------------------------------------------
#ifndef form1H
#define form1H
//---------------------------------------------------------------------------
#pragma option push -b-
#include <vcl.h>
#include <ExtCtrls.hpp>
#pragma option pop
//---------------------------------------------------------------------------
class TForm1 : public TForm
{
__published:	// IDE-managed Components
    TTimer *Timer1;
    void __fastcall FormCreate(TObject *Sender);
    void __fastcall FormDestroy(TObject *Sender);
    void __fastcall FormActivate(TObject *Sender);
    void __fastcall FormPaint(TObject *Sender);
    void __fastcall FormClose(TObject *Sender);
    void __fastcall Timer1Timer(TObject *Sender);
public:		// user declarations
    /* The shipped TForm1's own members (instance size 0x2B8 = 696 measured in
       the shipped .data VMT; member offsets from the row-proven Form1 view,
       viewdecl.h).  Not published, so absent from the RTTI field table. */
    void *dx;                     /* +0x1E0  UveDX/DXx */
    void *f1E4;                   /* +0x1E4  UveListOwner* */
    void *f1E8;                   /* +0x1E8  UveListOwner* */
    void *f1EC;                   /* +0x1EC  UveListOwner* */
    unsigned char f1F0;           /* +0x1F0 */
    unsigned char f1F1;           /* +0x1F1 */
    unsigned char f1F2;           /* +0x1F2 */
    char pad2[0x20C - 0x1F3];
    void *spr20c;                 /* +0x20C */
    char pad3[0x250 - 0x210];
    void *spr250;                 /* +0x250 */
    void *spr254;                 /* +0x254 */
    char pad4[0x260 - 0x258];
    void *snd260;                 /* +0x260  Snd* */
    char pad5[0x298 - 0x264];
    void *f298;                   /* +0x298  GameController* */
    void *f29C;                   /* +0x29C  Messenger* */
    char pad6[0x2A8 - 0x2A0];
    void *f2A8;                   /* +0x2A8  SpriteFont* */
    void *f2AC;                   /* +0x2AC  SpriteFont* */
    char pad7[0x2B4 - 0x2B0];
    unsigned char f2B4;           /* +0x2B4 */
    virtual __fastcall TForm1(TComponent* Owner);
    inline Graphics::TBrush *brush0C8() { return *(Graphics::TBrush **)((char *)this + 0xC8); }
};
//---------------------------------------------------------------------------
extern TForm1 *Form1;
//---------------------------------------------------------------------------
#endif
