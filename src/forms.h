/* The two application forms, declared once with their IDE-managed
 * (__published) components, exactly as the .dfm resources require them.
 *
 * Evidence for the published fields is the program's own streaming data:
 *   res/TFORM1.bin  ... "TTimer" "Timer1" ... "OnTimer" "Timer1Timer"
 *   res/TFORM2.bin  ... "TMemo"  "Memo1"  ...
 * A TForm reads that resource at run time and instantiates the components by
 * class name, so StdCtrls::TMemo and ExtCtrls::TTimer are part of the program -
 * which is also why the original's .rsrc carries their two resource strings
 * ("Text exceeds memo capacity", "Not enough timers available") and ours did
 * not until these declarations existed.
 *
 * WinMain passes __classid(TForm1) / __classid(TForm2) to CreateForm, so the
 * field tables above are emitted and the linker pulls both VCL units.
 */
#ifndef CI_FORMS_H
#define CI_FORMS_H
#include <vcl.h>

class TForm1 : public TForm
{
__published:
  Extctrls::TTimer *Timer1;             // OnTimer = Timer1Timer
  void __fastcall FormCreate(TObject *Sender);
  void __fastcall FormDestroy(TObject *Sender);
  void __fastcall FormActivate(TObject *Sender);
  void __fastcall FormPaint(TObject *Sender);
  void __fastcall FormClose(TObject *Sender);   // OnClose = FormClose, .dfm-published; 1-byte body @0x40D628
  int  __fastcall Timer1Timer(TObject *Sender);
public:
  __fastcall TForm1(TComponent* Owner);
};

class TForm2 : public TForm
{
__published:
  Stdctrls::TMemo *Memo1;
public:
  __fastcall TForm2(TComponent* Owner);
};

#endif
