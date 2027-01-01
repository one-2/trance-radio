// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.Manifest
import android.app.Activity
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.widget.AdapterView
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.LinearLayout
import android.widget.Spinner

/** The one screen: the monkey, the stations, Play/Stop. */
class MainActivity : Activity() {
    private lateinit var monkey: MonkeyView
    private lateinit var button: Button

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        val pad = (24 * resources.displayMetrics.density).toInt()
        monkey = MonkeyView(this).apply {
            contentDescription = getString(R.string.monkey)
            setOnClickListener { toggle() }
        }
        val stations = Spinner(this).apply {
            adapter = ArrayAdapter(this@MainActivity, android.R.layout.simple_spinner_item, Native.stations())
                .apply { setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item) }
            setSelection(Player.station)
            onItemSelectedListener = object : AdapterView.OnItemSelectedListener {
                override fun onItemSelected(parent: AdapterView<*>?, view: View?, position: Int, id: Long) {
                    Player.station = position
                }

                override fun onNothingSelected(parent: AdapterView<*>?) {}
            }
        }
        button = Button(this).apply { setOnClickListener { toggle() } }
        val inner = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER_HORIZONTAL
            setPadding(pad, pad, pad, pad)
            addView(monkey, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
            addView(stations, LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT)
            addView(button, LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT)
        }
        // fitsSystemWindows replaces a view's own padding, so it goes on an outer view.
        setContentView(LinearLayout(this).apply {
            fitsSystemWindows = true
            addView(inner, LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.MATCH_PARENT)
        })
    }

    override fun onResume() {
        super.onResume()
        Player.onChange = { show() }
        show()
    }

    override fun onPause() {
        Player.onChange = null
        super.onPause()
    }

    private fun show() {
        button.setText(if (Player.playing) R.string.stop else R.string.play)
        monkey.invalidate()
    }

    private fun toggle() {
        val service = Intent(this, PlaybackService::class.java)
        if (Player.playing) {
            startService(service.setAction(PlaybackService.ACTION_STOP))
            return
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) {
            requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 0)
        }
        startForegroundService(service)
    }
}
