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
import android.media.MediaMetadata
import android.media.session.MediaSession
import android.media.session.PlaybackState
import android.os.Build
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager

/**
 * The radio: on from the first screen, muted, until the app is swiped from the recent apps. Only an unmuted radio
 * holds the audio focus. The notification and a headset's keys work the mute.
 */
class PlaybackService : Service() {
    private val main = Handler(Looper.getMainLooper())
    private var audio: AudioThread? = null
    private var focus: AudioFocusRequest? = null
    private var wakeLock: PowerManager.WakeLock? = null
    private lateinit var session: MediaSession

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        session = MediaSession(this, "tranceradio")
        session.setCallback(object : MediaSession.Callback() {
            override fun onPlay() = setMuted(false)

            // Pause on a muted radio unmutes, as on the web page.
            override fun onPause() = setMuted(!Player.muted)
        }, main)
        session.setMetadata(
            MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE, getString(R.string.app_name)).build()
        )
        publish()
        session.isActive = true
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        // First: Android ends an app whose foreground service does not do this within seconds.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            startForeground(NOTIFICATION_ID, notification(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK)
        } else {
            startForeground(NOTIFICATION_ID, notification())
        }
        if (audio == null) start()
        if (intent?.action == ACTION_MUTE) setMuted(!Player.muted)
        return START_NOT_STICKY
    }

    // Swiped from the recent apps: the one way to switch the radio off.
    override fun onTaskRemoved(rootIntent: Intent?) {
        end()
    }

    override fun onDestroy() {
        release()
        session.release()
    }

    private fun start() {
        wakeLock = getSystemService(PowerManager::class.java)
            .newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "tranceradio:playback")
            .apply { acquire() }
        audio = AudioThread(cacheDir, last) { failed -> main.post { if (failed === audio) end() } }
        last = audio
        Player.onChange?.invoke()
    }

    private fun setMuted(muted: Boolean) {
        if (muted) {
            dropFocus()
        } else if (!takeFocus()) {
            return
        }
        Player.muted = muted
        publish()
        getSystemService(NotificationManager::class.java).notify(NOTIFICATION_ID, notification())
        Player.onChange?.invoke()
    }

    /** False: refused, and the radio stays muted. Delayed (during a call): the sound comes with the focus. */
    private fun takeFocus(): Boolean {
        dropFocus()
        val request = AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(ATTRIBUTES)
            .setAcceptsDelayedFocusGain(true)
            .setOnAudioFocusChangeListener({ change -> focusChanged(change) }, main)
            .build()
        val result = getSystemService(AudioManager::class.java).requestAudioFocus(request)
        if (result == AudioManager.AUDIOFOCUS_REQUEST_FAILED) return false
        focus = request
        Player.held = result == AudioManager.AUDIOFOCUS_REQUEST_DELAYED
        return true
    }

    // A short duck (a notification sound) is Android's work.
    private fun focusChanged(change: Int) {
        when (change) {
            AudioManager.AUDIOFOCUS_GAIN -> Player.held = false
            AudioManager.AUDIOFOCUS_LOSS_TRANSIENT -> Player.held = true   // a call
            AudioManager.AUDIOFOCUS_LOSS -> setMuted(true)                 // another player: it does not end
        }
    }

    private fun dropFocus() {
        focus?.let { getSystemService(AudioManager::class.java).abandonAudioFocusRequest(it) }
        focus = null
        Player.held = false
    }

    private fun release() {
        audio?.stop()
        audio = null
        dropFocus()
        wakeLock?.release()
        wakeLock = null
        Player.muted = true
        Player.heard = null
        Player.onChange?.invoke()
    }

    private fun end() {
        release()
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf()
    }

    private fun publish() {
        val state = if (Player.muted) PlaybackState.STATE_PAUSED else PlaybackState.STATE_PLAYING
        session.setPlaybackState(
            PlaybackState.Builder()
                .setActions(PlaybackState.ACTION_PLAY or PlaybackState.ACTION_PAUSE or PlaybackState.ACTION_PLAY_PAUSE)
                .setState(state, PlaybackState.PLAYBACK_POSITION_UNKNOWN, 1f)
                .build()
        )
    }

    private fun notification(): Notification {
        getSystemService(NotificationManager::class.java).createNotificationChannel(
            NotificationChannel(CHANNEL_ID, getString(R.string.channel), NotificationManager.IMPORTANCE_LOW)
        )
        val open = PendingIntent.getActivity(
            this, 0, Intent(this, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE
        )
        val mute = PendingIntent.getService(
            this, 1, Intent(this, PlaybackService::class.java).setAction(ACTION_MUTE), PendingIntent.FLAG_IMMUTABLE
        )
        val icon = if (Player.muted) android.R.drawable.ic_media_play else android.R.drawable.ic_media_pause
        val label = getString(if (Player.muted) R.string.unmute else R.string.mute)
        return Notification.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_cymbals)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(getString(if (Player.muted) R.string.muted else R.string.playing))
            .setContentIntent(open)
            .addAction(Notification.Action.Builder(Icon.createWithResource(this, icon), label, mute).build())
            .setStyle(Notification.MediaStyle().setMediaSession(session.sessionToken).setShowActionsInCompactView(0))
            .setOngoing(true)
            .build()
    }

    companion object {
        const val ACTION_MUTE = "io.github.one_2.tranceradio.MUTE"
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
