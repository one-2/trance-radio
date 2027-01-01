// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.Manifest
import android.app.Activity
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.view.KeyEvent
import android.widget.LinearLayout

/** The one screen: the head unit with the monkey on top. */
class MainActivity : Activity() {
    private lateinit var radio: RadioView
    private val stations by lazy { Native.stations().size }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        // Android 13+ shows the notification only with this.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) {
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 0)
        }
        radio = RadioView(this) { press(it) }
        // fitsSystemWindows replaces a view's own padding, so it goes on an outer view.
        setContentView(LinearLayout(this).apply {
            fitsSystemWindows = true
            addView(radio, LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.MATCH_PARENT)
        })
    }

    override fun onResume() {
        super.onResume()
        Player.onChange = { radio.describe() }
        radio.describe()
        // The radio is always on: it starts, muted, with the screen. Nothing happens if it runs already.
        send(null)
    }

    override fun onPause() {
        Player.onChange = null
        super.onPause()
    }

    // A keyboard: 1-6 station, b bank, space mute, arrows previous/next.
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val button = when (val code = event.keyCode) {
            in KeyEvent.KEYCODE_1..KeyEvent.KEYCODE_6 -> RadioView.PRESET + code - KeyEvent.KEYCODE_1
            KeyEvent.KEYCODE_SPACE -> RadioView.MUTE
            KeyEvent.KEYCODE_B -> RadioView.BAND
            KeyEvent.KEYCODE_DPAD_LEFT -> RadioView.PREVIOUS
            KeyEvent.KEYCODE_DPAD_RIGHT -> RadioView.NEXT
            else -> return super.dispatchKeyEvent(event)
        }
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) press(button)
        return true
    }

    private fun press(button: Int) {
        when (button) {
            RadioView.MUTE -> send(PlaybackService.ACTION_MUTE)
            RadioView.PREVIOUS -> tune((Player.station + stations - 1) % stations)
            RadioView.NEXT -> tune((Player.station + 1) % stations)
            RadioView.DISPLAY -> Player.mode = (Player.mode + 1) % 3
            // BAND changes what the preset keys pick, not the station that plays.
            RadioView.BAND -> Player.bank = (Player.bank + 1) % ((stations + RadioView.PRESETS - 1) / RadioView.PRESETS)
            else -> {
                val at = Player.bank * RadioView.PRESETS + button - RadioView.PRESET
                if (at < stations) tune(at)   // a keyboard reaches the keys that are off too
            }
        }
        radio.describe()
    }

    // The keys show the bank of the station tuned.
    private fun tune(station: Int) {
        Player.station = station
        Player.bank = station / RadioView.PRESETS
    }

    private fun send(action: String?) {
        startForegroundService(Intent(this, PlaybackService::class.java).setAction(action))
    }
}
