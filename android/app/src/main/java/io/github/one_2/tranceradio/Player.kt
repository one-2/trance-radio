// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

/** What the screen and the service share. One process, so a plain object. */
object Player {
    /** The frame that left the speaker at time `nanos` (System.nanoTime). */
    class Heard(val frame: Long, val nanos: Long, val written: Long) {
        fun now(): Long {
            val since = (System.nanoTime() - nanos) * Native.RATE / 1_000_000_000L
            return (frame + since).coerceIn(0L, written)
        }
    }

    /** Set on the main thread by PlaybackService. */
    var playing = false
    var onChange: (() -> Unit)? = null

    /** The display's look (DISP). Main thread. */
    var mode = 0

    @Volatile var station = 0
    @Volatile var heard: Heard? = null
}
