// Included by CDSYS.c and the XA mixer tests.
#include <common.h>
#include <platform/native_audio.h>

static void CDSYS_NativeUpdateXAFade(bool playing, int steps)
{
	if (sdata->XA_State == XA_FADING)
	{
		// The mixer can finish its own sector-timed fade between game ticks.
		// Never wait for the game's older volume to count down after that.
		int step = sdata->XA_VolumeDeduct;
		int volume = sdata->XA_VolumeBitshift;
		if (steps < 1) { steps = 1; }
		if (playing && step > 0 && volume > 0 && steps <= (volume - 1) / step)
		{
			volume -= steps * step;
			sdata->XA_VolumeBitshift = volume;
			NativeAudio_SetXAVolume(volume, volume);
			return;
		}
		sdata->XA_VolumeBitshift = 0;
		sdata->XA_boolFinished = 0;
		NativeAudio_StopXA();
	}
	else if (playing) { return; }

	if (sdata->XA_State != XA_IDLE)
	{
		sdata->XA_PauseFrame = sdata->gGT->frameTimer_MainFrame_ResetDB;
		sdata->XA_State = XA_IDLE;
	}
	sdata->XA_MaxSampleVal = 0;
	sdata->XA_MaxSampleValInArr = 0;
}
