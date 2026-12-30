// Juste assez de HLSL en C++ pour compiler telles quelles les formules des matériaux (extract.py).
#pragma once
#include <cmath>

namespace Hlsl
{
	struct float2 { float x = 0, y = 0; float2() = default; template <class A, class B> float2(A X, B Y) : x(static_cast<float>(X)), y(static_cast<float>(Y)) {} };
	struct float3
	{
		float x = 0, y = 0, z = 0;
		float3() = default;
		template <class A, class B, class C> float3(A X, B Y, C Z) : x(static_cast<float>(X)), y(static_cast<float>(Y)), z(static_cast<float>(Z)) {}
	};
#define HLSL_OP(op) \
	inline float2 operator op(float2 a, float2 b) { return float2(a.x op b.x, a.y op b.y); } \
	inline float2 operator op(float2 a, float b) { return float2(a.x op b, a.y op b); } \
	inline float3 operator op(float3 a, float3 b) { return float3(a.x op b.x, a.y op b.y, a.z op b.z); } \
	inline float3 operator op(float3 a, float b) { return float3(a.x op b, a.y op b, a.z op b); }
	HLSL_OP(+) HLSL_OP(-) HLSL_OP(*) HLSL_OP(/)
#undef HLSL_OP
	inline float2 operator-(float b, float2 a) { return float2(b - a.x, b - a.y); }
	inline float3 operator-(float b, float3 a) { return float3(b - a.x, b - a.y, b - a.z); }
	inline float2 operator*(float b, float2 a) { return a * b; }
	inline float3 operator*(float b, float3 a) { return a * b; }
	inline float2 operator-(float2 a) { return a * -1.f; }
	inline float3 operator-(float3 a) { return a * -1.f; }
	inline float3& operator-=(float3& a, float3 b) { a = a - b; return a; }
	inline float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
	inline float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
	inline float length(float2 a) { return std::sqrt(dot(a, a)); }
	inline float length(float3 a) { return std::sqrt(dot(a, a)); }
	inline float3 cross(float3 a, float3 b) { return float3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
	inline float floor(float a) { return std::floor(a); }
	inline float2 floor(float2 a) { return float2(std::floor(a.x), std::floor(a.y)); }
	inline float3 floor(float3 a) { return float3(std::floor(a.x), std::floor(a.y), std::floor(a.z)); }
	inline float frac(float a) { return a - std::floor(a); }
	inline float3 frac(float3 a) { return a - floor(a); }
	inline float min(float a, float b) { return a < b ? a : b; }
	inline float max(float a, float b) { return a > b ? a : b; }
	inline float clamp(float a, float lo, float hi) { return min(max(a, lo), hi); }
	inline float2 clamp(float2 a, float2 lo, float2 hi) { return float2(clamp(a.x, lo.x, hi.x), clamp(a.y, lo.y, hi.y)); }
	inline float saturate(float a) { return clamp(a, 0.f, 1.f); }
	inline float step(float edge, float a) { return a >= edge ? 1.f : 0.f; }
	inline float smoothstep(float a, float b, float x) { const float t = saturate((x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
	inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
	inline float2 lerp(float2 a, float2 b, float t) { return a + (b - a) * t; }
	inline float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; }
	inline float sin(float a) { return std::sin(a); }
	inline float cos(float a) { return std::cos(a); }
	inline float exp(float a) { return std::exp(a); }
	inline float pow(float a, float b) { return std::pow(a, b); }
	inline float abs(float a) { return std::fabs(a); }
	// Le sol est plat dans l'aperçu : sa normale monte
	inline float3 ddx(float3) { return float3(1, 0, 0); }
	inline float3 ddy(float3) { return float3(0, 1, 0); }
#include "formulas.h"
}
