// Colours of hot bodies, and from light to what a screen shows. Metal only.

#pragma once

#include <metal_stdlib>

using namespace metal;

/// To linear sRGB from CIE XYZ. By columns: what X, Y and Z each add.
constant float3x3 SRGB_FROM_XYZ =
	float3x3(float3(3.2404542f, -0.9692660f, 0.0556434f),
			 float3(-1.5371385f, 1.8760108f, -0.2040259f),
			 float3(-0.4985314f, 0.0415560f, 1.0572252f));

/// Linear sRGB colour of a black body, scaled to unit luminance. Chromaticity
/// from the cubic fit of Kim et al. (2002), valid from 1667 K to 25000 K.
static float3 black_body_color(float kelvin) {
	const float t = 1000.0f / clamp(kelvin, 1667.0f, 25000.0f);
	const float x =
		t > 0.25f
			? ((-0.2661239f * t - 0.2343589f) * t + 0.8776956f) * t + 0.179910f
			: ((-3.0258469f * t + 2.1070379f) * t + 0.2226347f) * t + 0.240390f;
	float y;
	if (t > 1000.0f / 2222.0f)
		y = ((-1.1063814f * x - 1.34811020f) * x + 2.18555832f) * x -
			0.20219683f;
	else if (t > 0.25f)
		y = ((-0.9549476f * x - 1.37418593f) * x + 2.09137015f) * x -
			0.16748867f;
	else
		y = ((3.0817580f * x - 5.87338670f) * x + 3.75112997f) * x -
			0.37001483f;

	const float3 xyz = float3(x, y, 1.0f - x - y) / y;
	return max(SRGB_FROM_XYZ * xyz, float3(0.0f));
}

/// Narkowicz's fit of the ACES film curve.
static float3 tone_map(float3 color) {
	const float3 mapped = (color * (2.51f * color + 0.03f)) /
						  (color * (2.43f * color + 0.59f) + 0.14f);
	return saturate(mapped);
}

static float3 encode_srgb(float3 color) {
	return select(
		1.055f * pow(max(color, float3(0.0031308f)), float3(1.0f / 2.4f)) -
			0.055f,
		12.92f * color,
		color <= float3(0.0031308f));
}
