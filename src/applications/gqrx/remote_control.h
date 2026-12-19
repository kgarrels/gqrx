/* -*- c++ -*- */
/*
 * Gqrx SDR: Software defined radio receiver powered by GNU Radio and Qt
 *           https://gqrx.dk/
 *
 * Copyright 2013 Alexandru Csete OZ9AEC.
 *
 * Gqrx is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * Gqrx is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Gqrx; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */
#ifndef REMOTE_CONTROL_H
#define REMOTE_CONTROL_H

#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtNetwork>
#include <set>

/* For gain_t and gain_list_t */
#include "qtgui/dockinputctl.h"
#include "rig_sync_config.h"

class RigSync;

/*! \brief Simple TCP server for remote control.
 *
 * The TCP interface is compatible with the hamlib rigtctld so that applications
 * gpredict can be used with gqrx without any modifications.
 *
 * The hamlib rigctld protocol is described in the man page
 * http://hamlib.sourceforge.net/pdf/rigctld.8.pdf
 * but here is a summary.
 *
 *   client:  F 144500000\n       # set frequency in Hz
 *     gqrx:  RPRT 0\n            # 0 means no error
 *
 *   client:  f\n                 # get frequency
 *     gqrx:  144500000\n         # gqrx replies with frequency in Hz
 *
 * We also have some gqrx specific commands:
 *
 *  close: Close connection (useful for interactive telnet sessions).
 *  rigsync [status|on|off]: TS-890 sync (see RigSync), if built with QtSerialPort.
 *
 *
 * FIXME: The server code is very minimalistic and probably not very robust.
 */
class RemoteControl : public QObject, private RigSyncGqrx
{
    Q_OBJECT
public:
    explicit RemoteControl(QObject *parent = 0);
    ~RemoteControl();

    void start_server(void);
    void stop_server(void);

    void readSettings(QSettings *settings);
    void saveSettings(QSettings *settings) const;

    void setPort(int port);
    int  getPort(void) const
    {
        return rc_port;
    }

    void setHosts(QStringList hosts);
    QStringList getHosts(void) const
    {
        return rc_allowed_hosts;
    }
    void setReceiverStatus(bool enabled);
    void setGainStages(gain_list_t &gain_list);

    /* TS-890 sync. The config is kept even when gqrx is built without it. */
    static bool   rigSyncAvailable();
    RigSyncConfig rigSyncConfig() const
    {
        return rig_sync_cfg;
    }
    void          setRigSyncConfig(const RigSyncConfig &config);
    QString       rigSyncStatus() const;

    /* Application launched with gqrx and quit when gqrx exits (e.g. Audio Hijack) */
    bool    launchAppEnabled() const { return launch_app_enabled; }
    QString launchAppPath() const { return launch_app_path; }
    void    setLaunchApp(bool enabled, const QString &path);

public slots:
    void setNewFrequency(qint64 freq);
    void setFilterOffset(qint64 freq);
    void setLnbLo(double freq_mhz);
    void setBandwidth(qint64 bw);
    void setSignalLevel(float level);
    void setMode(int mode);
    void setPassband(int passband_lo, int passband_hi);
    void setSquelchLevel(double level);
    void setNoisefloor(double level);
    void setAudioGain(float gain);
    void setAudioMuted(bool muted);
    void startAudioRecorder(QString unused);
    void stopAudioRecorder();
    void startIqRecorder(QString unused1, QString unused2);
    void stopIqRecorder();
    bool setGain(QString name, double gain);
    void setRDSstatus(bool enabled);
    void rdsPI(QString program_id);
    void setRdsStation(QString name);
    void setRdsRadiotext(QString text);

signals:
    void newFrequency(qint64 freq);
    void newFilterOffset(qint64 offset);
    void newLnbLo(double freq_mhz);
    void newMode(int mode);
    void newPassband(int passband);
    void newSquelchLevel(double level);
    void newAudioGain(float gain);
    void startAudioRecorderEvent();
    void stopAudioRecorderEvent();
    void startIqRecorderEvent();
    void stopIqRecorderEvent();
    void gainChanged(QString name, double value);
    void dspChanged(bool value);
    void newRDSmode(bool value);
    void newAudioMuted(bool muted);
    void bookmarksChanged(bool value);

private slots:
    void acceptConnection();
    void startRead();
    void socketDisconnect();

private:
    QTcpServer  rc_server;         /*!< The active server object. */
	std::set<QTcpSocket*> rc_sockets; /*!< The active socket objects. */

    QStringList rc_allowed_hosts;  /*!< Hosts where we accept connection from. */
    int         rc_port;           /*!< The port we are listening on. */
    bool        initialized;        // remote needs to receiv one F telegram before it answers

    qint64      rc_freq;
    qint64      rc_filter_offset;
    qint64      bw_half;
    double      rc_lnb_lo_mhz;     /*!< Current LNB LO freq in MHz */

    int         rc_mode;           /*!< Current mode. */
    int         rc_passband_lo;    /*!< Current low cutoff. */
    int         rc_passband_hi;    /*!< Current high cutoff. */
    bool        rds_status;        /*!< RDS decoder enabled */
    float       signal_level;      /*!< Signal level in dBFS */
    double      squelch_level;     /*!< Squelch level in dBFS */
    float       noisefloor;        /* noisfloor from plotter */
    float       audio_gain;        /*!< Audio gain in dB */
    QString     rc_program_id;     /*!< RDS Program identification */
    QString     rds_station;       /*!< RDS program service (station) name */
    QString     rds_radiotext;     /*!< RDS Radiotext */
    bool        audio_recorder_status; /*!< Audio recording enabled */
    bool        iq_recorder_status;    /*!< IQ recording enabled */
    bool        receiver_running;  /*!< Whether the receiver is running or not */
    bool        hamlib_compatible;
    gain_list_t gains;             /*!< Possible and current gain settings */
    bool        is_audio_muted;

    RigSyncConfig rig_sync_cfg;    /*!< TS-890 sync settings */
    RigSync      *rig_sync;        /*!< TS-890 sync, nullptr if not built in */

    bool        launch_app_enabled;   /*!< Launch launch_app_path with gqrx */
    QString     launch_app_path;      /*!< Application to launch */
    QString     launched_app;         /*!< App we launched and must quit, empty if none */
    QProcess    launch_proc;          /*!< The launched app (not on macOS) */
    void        launchApp();
    void        quitLaunchedApp();

    void        setNewRemoteFreq(qint64 freq);
    void        addBookmark(QString name, QString tag);

    /* RigSyncGqrx: the TS-890 sync changes gqrx through these */
    void        rigTune(qint64 hz) override;
    void        rigSetMode(int mode, int passband) override;
    void        rigQuickMemory() override;
    void        rigPoweredOff() override;
    int         modeStrToInt(QString mode_str);
    QString     intToModeStr(int mode);

    /* RC commands */
    QString     cmd_get_freq() const;
    QString     cmd_set_freq(QStringList cmdlist);
    QString     cmd_get_mode();
    QString     cmd_set_mode(QStringList cmdlist);
    QString     cmd_get_level(QStringList cmdlist);
    QString     cmd_set_level(QStringList cmdlist);
    QString     cmd_get_func(QStringList cmdlist);
    QString     cmd_set_func(QStringList cmdlist);
    QString     cmd_get_vfo() const;
    QString     cmd_set_vfo(QStringList cmdlist);
    QString     cmd_get_split_vfo() const;
    QString     cmd_set_split_vfo();
    QString     cmd_get_info() const;
    QString     cmd_get_param(QStringList cmdlist);
    QString     cmd_AOS();
    QString     cmd_LOS();
    QString     cmd_lnb_lo(QStringList cmdlist);
    QString     cmd_dump_state() const;
    QString     cmd_bookmark_add(QStringList cmdlist);
    QString     cmd_rigsync(QStringList cmdlist);

};

#endif // REMOTE_CONTROL_H
