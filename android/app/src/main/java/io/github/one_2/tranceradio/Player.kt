// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.os.SystemClock

/** What the screen and the service share. One process, so a plain object. */
object Player {
    /** The frame that left the speaker at time `nanos` (System.nanoTime). */
    class Heard(val frame: Long, val nanos: Long, val written: Long) {
        fun now(): Long {
            val since = (System.nanoTime() - nanos) * Native.RATE / 1_000_000_000L
            return (frame + since).coerceIn(0L, written)
        }
    }

    /** Set on the main thread by PlaybackService. The radio is always on; it starts muted. */
    @Volatile var muted = true
    /** The system has the sound for now (a call): silent until it gives it back. */
    @Volatile var held = false
    var onChange: (() -> Unit)? = null

    /** The display's look (DISP). Main thread. */
    var mode = 0

    @Volatile var station = 0

    /** The bank that the preset keys show (BAND). Main thread. */
    var bank = 0

    // Set once for the process: every station's programme, and the time they have all played since.
    val seed = System.currentTimeMillis()
    private val loaded = SystemClock.elapsedRealtime()   // goes on while the phone sleeps
    fun secondsSinceLoad() = (SystemClock.elapsedRealtime() - loaded) / 1000.0

    /** Times the AudioTrack ran out of audio since the start. */
    @Volatile var underruns = 0
    @Volatile var heard: Heard? = null
}
