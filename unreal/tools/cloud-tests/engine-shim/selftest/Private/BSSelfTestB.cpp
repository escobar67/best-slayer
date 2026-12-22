#include "BSSelfTest.h"
namespace { float Doublon(float V) { return V * 2.f; } }   // ATTENDU: redefinition of 'Doublon'
float SelfB() { return Doublon(1.f); }
float ABSSelfTest::Somme(float A) const { if (A > 0.f) { return A; } }   // ATTENDU: non-void
