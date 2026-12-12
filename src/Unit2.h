//---------------------------------------------------------------------------
#ifndef form2H
#define form2H
//---------------------------------------------------------------------------
#pragma option push -b-
#include <vcl.h>
#include <StdCtrls.hpp>
#pragma option pop
//---------------------------------------------------------------------------
class TForm2 : public TForm
{
__published:	// IDE-managed Components
    TMemo *Memo1;
public:		// user declarations
    virtual __fastcall TForm2(TComponent* Owner);
};
//---------------------------------------------------------------------------
extern TForm2 *Form2;
//---------------------------------------------------------------------------
#endif
