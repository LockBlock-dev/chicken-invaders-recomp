#pragma option push -b-   /* Delphi $Z1-style enums: the VCL chain layout must match VCL35.LIB (TCustomForm=476) */
//---------------------------------------------------------------------------
#include <vcl.h>
#pragma hdrstop

#include "Unit2.h"
#include <string.h>
//---------------------------------------------------------------------------
/* NOTE (measured): `#pragma resource "*.dfm"` is rejected by BCC32 5.3 -c
 * ("Bad pragma directive syntax") - the DFM/RCDATA enters the exe through
 * the project .res (ILINK32's RES argument), not through the object. */
TForm2 *Form2;
//---------------------------------------------------------------------------
/* Shipped-Unit2 model: TForm2 is the hiscores window (Align=alClient memo
 * over the ChickenInvaders.hst table).  The shipped .text band
 * 0x40EC60..0x40F5D0 is this unit's compiled object: its 88-B ctor row
 * (@0x40F2F8, the code_manifest @TForm2::$bctr row) sits with the unit's
 * package copies (@Forms@TForm ctor/dtor @$bctr/$bdtr, the
 * IOleForm/IUnknown DelphiInterface dtors, @Sysutils::Exception dtor,
 * @Classes@TComponent@UpdateRegistry) AND the second
 * @Classes@THandleStream/@Classes@TStream dtor pair (0x40EF30/0x40F080,
 * .edata ordinals 4 and 7).  Those stream dtors are header-emitted (0x in
 * VCL35.LIB), once per odr-using TU.  NOTE (contentshape 2026-12-09): the
 * old "the pair proves the shipped Unit2 compiled the hiscores rows"
 * inference is DISPROVEN by the pool evidence - the shipped HST rows
 * reference "ChickenInvaders.hst" at 0x44D65D/0x672/0x686 from 0x4091DC/
 * 0x409350, inside the UI module's pool (0x44D414..0x44D7BE) and its .text
 * band; the shipped exe carries exactly three hst literals, all there.
 * The shipped Unit2-band pair is pulled by Unit2's own scaffold machinery,
 * not by the hiscores rows.  In our link the pair now comes from
 * unit_ui.obj (the moved rows' delete-fs sites) instead of this TU; the
 * .edata name set must be re-verified on the relink (one THandleStream+
 * TStream dtor pair still defined outside unit_game1x's cluster). */
/* The hiscores rows (HSC::save / LoadHiscores_HST) moved to unit_ui.cpp
 * (contentshape 2026-12-09): the shipped pool evidence places them in the
 * pool-sharing UI module.  Only the FileExistsY stub definition stays here. */
__fastcall TForm2::TForm2(TComponent* Owner)
    : TForm(Owner)
{
}
/* R52 F1: plain definition (no preceding PACKAGE declaration in this TU ->
 * no package export); corresponds to the shipped Unit2 FormB global. */
//---------------------------------------------------------------------------
/* ROUND 7: FileExistsY stub deleted - form1.cpp's LoadHiscores_HST now calls
 * the real UveFileManager_FindFirst (ff.cpp), as the shipped row does. */
//---------------------------------------------------------------------------
#pragma option pop
