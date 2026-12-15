#ifndef DRV_AUDIO_H
#define DRV_AUDIO_H

/* Initializes the audio device. Returns 1 on success, 0 if none is available. */
int drv_audio_init(void);

/* Presence check for an Intel HDA audio controller. Returns 1 if found. */
int drv_audio_hda_present(void);

#endif
