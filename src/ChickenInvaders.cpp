/* 0x40128C WinMain - 214 B, 56 instructions, EXACT(code).
 *
 * The C++Builder application entry, rebuilt from the real VCL headers:
 *
 *   WINAPI WinMain(HINSTANCE, HINSTANCE, char *, int)
 *   {
 *     try
 *     {
 *       Application->Initialize();                     // 0x42954C
 *       Application->Title = "Chicken Invaders";        // 0x429264 SetTitle(String),
 *                                                      // literal @0x44D254
 *       Application->CreateForm(<class>, <ptr>);        // 0x429564, twice
 *       Application->Run();                             // 0x4295E4
 *     }
 *     catch (Exception &e)
 *     {
 *       Application->ShowException(&e);                 // 0x4297B0
 *     }
 *     return 0;
 *   }
 *
 * Decoded facts:
 *  - `Application` is reached through an indirect global (`mov eax,ds:<ref>;
 *    mov eax,[eax]`) because the VCL import is fixed up at load time;
 *  - the two `CreateForm` calls pass a *class reference loaded from a global*
 *    (`mov edx,ds:<ADDR>`) and the address of a form variable: the first
 *    registers the object the rest of the game calls `g_ctx` (variable at
 *    0x45B1D0), the second a second form variable at 0x45C1D4.  The two class
 *    references are 0x4504CC and 0x450A38;
 *  - the function ends with `ret 0x10` (four 32-bit stdcall arguments).
 *
 * THE SHAPE THAT MATTERS (this is what makes it exact): the form pointer must
 * be passed as a *pointer variable loaded from memory* -
 *
 *     void **fpA = (void **)&Form1;
 *     Application->CreateForm(clsA, fpA);
 *
 * - not as the address constant `&Form1`.  With the address constant BCC emits
 * the cheap `mov ecx,<imm>` first and only then loads `Application` (two hops),
 * which reorders the two blocks and costs two edit ops
 * (`probe/zwm2.cpp`, `zwm3.cpp`: equal=46, 2 ops).  Loading the pointer from a
 * global makes the compiler emit the loads in the original's order
 * (`probe/zwm4.cpp`: equal=56, 0 ops).
 *
 * Also note: this body needs the VCL .res files, so the link line needs
 * `-L$CB/LIB/OBJ` in addition to `LIB` and `LIB/RELEASE` (CONTROLS.RES lives
 * there) - `probe/buildvcl.sh` now passes it.
 */
#include "forms.h"

/* R9: clsTmr/clsMmo deleted (were only __classid pull references; they forced a
 * 45-B TU static-init copy function @C2_3).  Extctrls/Stdctrls pull must now come
 * from the form component fields (forms.h Timer1/Memo1) - probe measured. */
/* R9: clsA/clsB globals deleted - shipped WinMain loads __classid(TForm1/TForm2)
 * cells directly (mov edx,[cell]); the globals forced a TU static-init copy
 * function (@C2_3, 45 B with clsTmr/clsMmo, ~21 B after P6). */
extern PACKAGE TForm *Form1;   /* R52 F1: shipped reads &Form1 through PACKAGE import cell */
extern PACKAGE TForm *Form2;

extern "C" int WINAPI WinMain(HINSTANCE, HINSTANCE, char *, int);

int WINAPI WinMain(HINSTANCE, HINSTANCE, char *, int)
{
  try
  {
    Application->Initialize();
    Application->Title = "Chicken Invaders";
    Application->CreateForm(__classid(TForm1), &Form1);
    Application->CreateForm(__classid(TForm2), &Form2);
    Application->Run();
  }
  catch (Exception &e)
  {
    Application->ShowException(&e);
  }
  return 0;
}
