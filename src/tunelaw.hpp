// The coarse-tune law shared by uVCO and Saws: knob 0..1 -> octaves above
// 0.1 Hz, piecewise-linear with a knee at center (cp = 0.5 = 440 Hz):
// steep below center (sub-audio sweep), shallower above (audio and LF
// rates). The engine and the Hz readouts both use these, so a tooltip can
// never drift from the sound.
#pragma once

static const float TUNE_OCT_MID = 12.106f;     // octaves at center (440 Hz)
static const float TUNE_OCT_LO_SLOPE = 24.212f; // octaves per knob unit below center
static const float TUNE_OCT_HI_SLOPE = 10.368f; // above center

static float tuneOct(float cp) {
	return (cp <= 0.5f) ? cp * TUNE_OCT_LO_SLOPE
		: TUNE_OCT_MID + (cp - 0.5f) * TUNE_OCT_HI_SLOPE;
}

static float tuneCpFromOct(float oct) {
	return (oct <= TUNE_OCT_MID) ? oct / TUNE_OCT_LO_SLOPE
		: 0.5f + (oct - TUNE_OCT_MID) / TUNE_OCT_HI_SLOPE;
}