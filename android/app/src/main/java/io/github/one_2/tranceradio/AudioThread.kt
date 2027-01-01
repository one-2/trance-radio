// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.media.AudioFormat
import android.media.AudioTimestamp
import android.media.AudioTrack
import android.os.Process
import java.io.File
import kotlin.concurrent.thread

/** Renders the radio into an AudioTrack until stop(). Only this thread touches the track and the radio. */
class AudioThread(
    private val cache: File,
    private val previous: AudioThread?,
    private val onFailure: (AudioThread) -> Unit,
) {
    @Volatile private var run = true
    private val worker = thread(name = "radio") { play() }

    fun stop() {
        run = false
    }

    private fun play() {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO)
        previous?.worker?.join()   // one radio at a time
        Player.heard = null
        if (!run) return
        // Sample folders that an earlier, killed process left.
        cache.listFiles { f -> f.name.startsWith("trance-radio-") && !used }?.forEach { it.deleteRecursively() }
        used = true

        var station = Player.station
        var session = create(station)
        var track: AudioTrack? = null
        try {
            check(session != 0L) { "the radio did not start" }
            track = newTrack()
            track.play()
            val audio = FloatArray(Native.CHUNK * 2)
            val stamp = AudioTimestamp()
            var written = 0L
            var fade = true      // a station is joined in the middle of a note
            var underruns = 0    // the track's count at the last look
            var volume = -1f
            Player.underruns = 0
            while (run) {
                if (station != Player.station) {
                    // A new radio, so the station starts at once; the half second already queued goes.
                    station = Player.station
                    Native.destroy(session)
                    session = create(station)
                    check(session != 0L) { "the radio did not start" }
                    track.pause()
                    track.flush()
                    track.play()
                    written = 0L
                    fade = true
                }
                // Muted, the radio goes on: only the volume is off.
                val wanted = if (Player.muted || Player.held) 0f else 1f
                if (volume != wanted) {
                    volume = wanted
                    track.setVolume(volume)
                }
                Native.render(session, audio)
                if (fade) {
                    for (i in 0 until FADE) {
                        audio[i * 2] *= i / FADE.toFloat()
                        audio[i * 2 + 1] *= i / FADE.toFloat()
                    }
                    fade = false
                }
                var at = 0
                while (at < audio.size && run) {
                    val n = track.write(audio, at, audio.size - at, AudioTrack.WRITE_BLOCKING)
                    check(n >= 0) { "AudioTrack.write: $n" }
                    at += n
                }
                written += at / 2
                // Only once the buffer has been full: an empty one at a start or a station change is no fault.
                val count = track.underrunCount
                if (written > 2L * track.bufferSizeInFrames) Player.underruns += count - underruns
                underruns = count
                // The played position, not the rendered one: the buffer holds about half a second.
                Player.heard = if (track.getTimestamp(stamp)) {
                    Player.Heard(stamp.framePosition, stamp.nanoTime, written)
                } else {
                    Player.Heard(track.playbackHeadPosition.toLong() and 0xFFFFFFFFL, System.nanoTime(), written)
                }
            }
        } catch (e: Exception) {
            android.util.Log.e("TranceRadio", "playback failed", e)
            onFailure(this)
        } finally {
            track?.pause()
            track?.flush()
            track?.release()
            if (session != 0L) Native.destroy(session)
        }
    }

    private fun create(station: Int) =
        Native.create(Player.seed, station, Player.secondsSinceLoad(), cache.absolutePath)

    private fun newTrack(): AudioTrack {
        val format = AudioFormat.Builder()
            .setEncoding(AudioFormat.ENCODING_PCM_FLOAT)
            .setSampleRate(Native.RATE)
            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
            .build()
        val least = AudioTrack.getMinBufferSize(
            Native.RATE, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_FLOAT
        )
        // Half a second of stereo floats (8 bytes a frame): enough when the screen is off.
        return AudioTrack.Builder()
            .setAudioAttributes(PlaybackService.ATTRIBUTES)
            .setAudioFormat(format)
            .setBufferSizeInBytes(maxOf(least, Native.RATE / 2 * 8))
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build()
    }

    private companion object {
        /** Frames of the fade-in: 10 ms. */
        const val FADE = Native.RATE / 100

        /** This process has made its own sample folder, which stays. */
        var used = false
    }
}
