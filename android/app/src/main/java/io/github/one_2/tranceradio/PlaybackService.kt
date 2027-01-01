// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Intent
import android.content.pm.ServiceInfo
import android.graphics.drawable.Icon
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager

/** Plays while the app is off the screen. Ends with Stop, or when another app or a call takes the sound. */
class PlaybackService : Service() {
    private val main = Handler(Looper.getMainLooper())
    private var audio: AudioThread? = null
    private var focus: AudioFocusRequest? = null
    private var wakeLock: PowerManager.WakeLock? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_STOP) {
            stop()
            return START_NOT_STICKY
        }
        // First: Android ends an app whose foreground service does not do this within seconds.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIFICATION_ID, notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        } else {
            startForeground(NOTIFICATION_ID, notification())
        }
        if (audio != null) return START_NOT_STICKY
        if (!takeFocus()) {
            stop()
            return START_NOT_STICKY
        }
        wakeLock = getSystemService(PowerManager::class.java)
            .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "tranceradio:playback")
            .apply { acquire() }
        audio = AudioThread(cacheDir, last) { failed -> main.post { if (failed === audio) stop() } }
        last = audio
        Player.playing = true
        Player.onChange?.invoke()
        return START_NOT_STICKY
    }

    override fun onDestroy() {
        release()
    }

    private fun takeFocus(): Boolean {
        val request = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(ATTRIBUTES)
            .setOnAudioFocusChangeListener({ change ->
                // A call or another player. A short duck (a notification sound) is Android's work.
                if (change == AudioManager.AUDIOFOCUS_LOSS || change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) stop()
            }, main)
            .build()
        focus = request
        return getSystemService(AudioManager::class.java).requestAudioFocus(request) ==
            AudioManager.AUDIOFOCUS_REQUEST_GRANTED
    }

    private fun release() {
        audio?.stop()
        audio = null
        focus?.let { getSystemService(AudioManager::class.java).abandonAudioFocusRequest(it) }
        focus = null
        wakeLock?.release()
        wakeLock = null
        Player.playing = false
        Player.heard = null
        Player.onChange?.invoke()
    }

    private fun stop() {
        release()
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    private fun notification(): Notification {
        getSystemService(NotificationManager::class.java).createNotificationChannel(
            NotificationChannel(CHANNEL_ID, getString(R.string.channel), NotificationManager.IMPORTANCE_LOW)
        )
        val open = PendingIntent.getActivity(
            this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE
        )
        val stop = PendingIntent.getService(
            this, 1, Intent(this, PlaybackService::class.java).setAction(ACTION_STOP), PendingIntent.FLAG_IMMUTABLE
        )
        return Notification.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_cymbals)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(getString(R.string.playing))
            .setContentIntent(open)
            .addAction(Notification.Action.Builder(Icon.createWithResource(this, R.drawable.ic_cymbals), getString(R.string.stop), stop).build())
            .setOngoing(true)
            .build()
    }

    companion object {
        const val ACTION_STOP = "io.github.one_2.tranceradio.STOP"
        private const val CHANNEL_ID = "playback"
        private const val NOTIFICATION_ID = 1

        /** The newest audio thread, also of a service that has ended: the next one waits for it. */
        private var last: AudioThread? = null

        val ATTRIBUTES: AudioAttributes = AudioAttributes.Builder()
            .setUsage(AudioAttributes.USAGE_MEDIA)
            .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
            .build()
    }
}
