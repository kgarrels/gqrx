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
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <QFileInfo>
#include <QProcess>
#include <QString>
#include <QStringList>
#include "remote_control.h"
#include "applications/gqrx/version.h"
#include "qtgui/dockrxopt.h"
#include "qtgui/bookmarks.h"

#ifdef WITH_RIG_SYNC
#include "rig_sync.h"

/* RigSync uses gqrx's mode numbers without depending on the GUI */
static_assert((int)RigSync::GQ_AM == (int)DockRxOpt::MODE_AM &&
              (int)RigSync::GQ_AM_SYNC == (int)DockRxOpt::MODE_AM_SYNC &&
              (int)RigSync::GQ_LSB == (int)DockRxOpt::MODE_LSB &&
              (int)RigSync::GQ_USB == (int)DockRxOpt::MODE_USB &&
              (int)RigSync::GQ_CWL == (int)DockRxOpt::MODE_CWL &&
              (int)RigSync::GQ_CWU == (int)DockRxOpt::MODE_CWU &&
              (int)RigSync::GQ_NFM == (int)DockRxOpt::MODE_NFM &&
              (int)RigSync::GQ_WFM_MONO == (int)DockRxOpt::MODE_WFM_MONO,
              "RigSync::GqMode must match DockRxOpt::rxopt_mode_idx");
#endif

#define DEFAULT_RC_PORT            7356
#define DEFAULT_RC_ALLOWED_HOSTS   "127.0.0.1"
#define DEFAULT_LAUNCH_APP_ENABLED true
#define DEFAULT_LAUNCH_APP_PATH    "/Applications/Audio Hijack.app"

Q_LOGGING_CATEGORY(remote, "remote")


RemoteControl::RemoteControl(QObject *parent) :
    QObject(parent)
{

    rc_freq = 0;
    rc_filter_offset = 0;
    bw_half = 740e3;
    rc_lnb_lo_mhz = 0.0;
    rc_mode = 0;
    rc_passband_lo = 0;
    rc_passband_hi = 0;
    rc_program_id = "0000";
    rds_station = QString("");
    rds_radiotext = QString("");
    rds_status = false;
    signal_level = -200.0;
    squelch_level = -150.0;
    audio_gain = -6.0;
    audio_recorder_status = false;
    iq_recorder_status = false;
    receiver_running = false;
    hamlib_compatible = false;
    is_audio_muted = false;

    rc_port = DEFAULT_RC_PORT;
    rc_allowed_hosts.append(DEFAULT_RC_ALLOWED_HOSTS);

    //rc_sockets = 0;
    
    initialized = false;            // we have not yet receveived a valid f telegram

    connect(&rc_server, SIGNAL(newConnection()), this, SLOT(acceptConnection()));

    launch_app_enabled = false;     // readSettings() applies the defaults

    rig_sync = nullptr;
#ifdef WITH_RIG_SYNC
    rig_sync = new RigSync(*this, this);    // changes gqrx through the rig*() functions below
#endif
}

RemoteControl::~RemoteControl()
{
    stop_server();
    quitLaunchedApp();
}

/*! \brief Set the application launched with gqrx.
 *
 * Takes effect at once: the app we launched before is quit, and the new one
 * is launched if enabled.
 */
void RemoteControl::setLaunchApp(bool enabled, const QString &path)
{
    const QString app = path.trimmed();
    const QString want = (enabled && !app.isEmpty()) ? app : QString();

    launch_app_enabled = enabled;
    launch_app_path = app;

    if (want == launched_app)
        return;

    quitLaunchedApp();
    if (!want.isEmpty())
        launchApp();
}

void RemoteControl::launchApp()
{
    qCInfo(remote) << "launch" << launch_app_path;
#ifdef Q_OS_MACOS
    // -g: keep gqrx in front, -j: launch hidden
    if (!QProcess::startDetached("open", {"-g", "-j", launch_app_path}))
    {
        qCWarning(remote) << "could not launch" << launch_app_path;
        return;
    }
#else
    launch_proc.start(launch_app_path, QStringList());
    if (!launch_proc.waitForStarted(3000))
    {
        qCWarning(remote) << "could not launch" << launch_app_path << launch_proc.errorString();
        return;
    }
#endif
    launched_app = launch_app_path;
}

void RemoteControl::quitLaunchedApp()
{
    if (launched_app.isEmpty())
        return;

    qCInfo(remote) << "quit" << launched_app;
#ifdef Q_OS_MACOS
    // SIGTERM the processes inside the app bundle. A polite AppleScript
    // quit is not enough: Audio Hijack refuses it (-128 "user canceled").
    const QString bundle = QFileInfo(launched_app).absoluteFilePath() + "/Contents/MacOS/";
    QProcess::startDetached("pkill", {"-f", bundle});
#else
    launch_proc.terminate();
    if (!launch_proc.waitForFinished(2000))
        launch_proc.kill();
#endif
    launched_app.clear();
}

/*! \brief Start the server. */
void RemoteControl::start_server()
{
    if (!rc_server.isListening())
        rc_server.listen(QHostAddress::Any, rc_port);
}

/*! \brief Stop the server. */
void RemoteControl::stop_server()
{
/*
	for(auto &sock : rc_sockets) {
        sock->close();
        sock->deleteLater();
	}
*/
	rc_sockets.clear();
	
    if (rc_server.isListening())
        rc_server.close();
    initialized = false;
}

/*! \brief Read settings. */
void RemoteControl::readSettings(QSettings *settings)
{
    if (!settings)
        return;

    settings->beginGroup("remote_control");

    // Get port number; restart server if running
    if (settings->contains("port"))
        setPort(settings->value("port").toInt());

    // Get list of allowed hosts
    if (settings->contains("allowed_hosts"))
        setHosts(settings->value("allowed_hosts").toStringList());

    setLaunchApp(settings->value("launch_app_enabled", DEFAULT_LAUNCH_APP_ENABLED).toBool(),
                 settings->value("launch_app", DEFAULT_LAUNCH_APP_PATH).toString());

    settings->endGroup();

    RigSyncConfig cfg;
    settings->beginGroup("rig_sync");
    cfg.enabled = settings->value("enabled", cfg.enabled).toBool();
    cfg.port = settings->value("port", cfg.port).toString();
    cfg.baud = settings->value("baud", cfg.baud).toInt();
    cfg.rtscts = settings->value("rtscts", cfg.rtscts).toBool();
    cfg.ssbFilter = settings->value("ssb_filter", cfg.ssbFilter).toString();
    // power = linked | wait; older configs had on_power_off = quit | wait
    const QString legacy = settings->value("on_power_off", "wait").toString() == "quit" ? "linked" : "wait";
    cfg.linkPower = settings->value("power", legacy).toString() == "linked";
    cfg.quickMemoryBookmark = settings->value("quick_memory_bookmark", cfg.quickMemoryBookmark).toBool();
    cfg.catPort = settings->value("cat_port", cfg.catPort).toInt();
    cfg.catHost = settings->value("cat_host", cfg.catHost).toString();
    settings->endGroup();
    setRigSyncConfig(cfg);
}

void RemoteControl::saveSettings(QSettings *settings) const
{
    if (!settings)
        return;

    settings->beginGroup("remote_control");

    if (rc_server.isListening())
        settings->setValue("enabled", true);
    else
        settings->remove("enabled");

    if (rc_port != DEFAULT_RC_PORT)
        settings->setValue("port", rc_port);
    else
        settings->remove("port");

    if (rc_allowed_hosts.count() > 0)
        settings->setValue("allowed_hosts", rc_allowed_hosts);
    else
        settings->remove("allowed_hosts");

    if (launch_app_enabled != DEFAULT_LAUNCH_APP_ENABLED)
        settings->setValue("launch_app_enabled", launch_app_enabled);
    else
        settings->remove("launch_app_enabled");

    if (launch_app_path != DEFAULT_LAUNCH_APP_PATH)
        settings->setValue("launch_app", launch_app_path);
    else
        settings->remove("launch_app");

    settings->endGroup();

    const RigSyncConfig &cfg = rig_sync_cfg;
    if (cfg == RigSyncConfig())
    {
        settings->remove("rig_sync");
        return;
    }
    settings->beginGroup("rig_sync");
    settings->setValue("enabled", cfg.enabled);
    settings->setValue("port", cfg.port);
    settings->setValue("baud", cfg.baud);
    settings->setValue("rtscts", cfg.rtscts);
    settings->setValue("ssb_filter", cfg.ssbFilter);
    settings->setValue("power", cfg.linkPower ? "linked" : "wait");
    settings->remove("on_power_off");
    settings->setValue("quick_memory_bookmark", cfg.quickMemoryBookmark);
    settings->setValue("cat_port", cfg.catPort);
    settings->setValue("cat_host", cfg.catHost);
    settings->endGroup();
}

bool RemoteControl::rigSyncAvailable()
{
#ifdef WITH_RIG_SYNC
    return true;
#else
    return false;
#endif
}

void RemoteControl::setRigSyncConfig(const RigSyncConfig &config)
{
    rig_sync_cfg = config;
#ifdef WITH_RIG_SYNC
    rig_sync->setConfig(config);
#else
    if (config.enabled)
        qWarning() << "TS-890 sync is enabled, but gqrx was built without QtSerialPort";
#endif
}

QString RemoteControl::rigSyncStatus() const
{
#ifdef WITH_RIG_SYNC
    return rig_sync->statusText();
#else
    return "unavailable (gqrx was built without QtSerialPort)";
#endif
}

/*! \brief Set new network port.
 *  \param port The new network port.
 *
 * If the server is running it will be restarted.
 *
 */
void RemoteControl::setPort(int port)
{
    if (port == rc_port)
        return;

    rc_port = port;
    if (rc_server.isListening())
    {
        rc_server.close();
        rc_server.listen(QHostAddress::Any, rc_port);
    }
}

void RemoteControl::setHosts(QStringList hosts)
{
    rc_allowed_hosts = hosts;
}


/*! \brief Accept a new client connection.
 *
 * This slot is called when a client opens a new connection.
 */
void RemoteControl::acceptConnection()
{
    auto socket = rc_server.nextPendingConnection();

    // check if host is allowed
    auto address = socket->peerAddress();

    for (auto allowed_host : rc_allowed_hosts)
    {
        if (address.isEqual(QHostAddress(allowed_host)))
        {
            rc_sockets.insert(socket);      // only track accepted clients
			connect(socket, SIGNAL(disconnected()), this, SLOT(socketDisconnect()));
            connect(socket, SIGNAL(readyRead()), this, SLOT(startRead()));
            return;
        }
    }

    std::cout << "*** Remote connection attempt from " << address.toString().toStdString()
              << " (not in allowed list)" << std::endl;
    socket->close();
    socket->deleteLater();
}

void RemoteControl::socketDisconnect()
{
	QTcpSocket *socket = (QTcpSocket*)sender();
	rc_sockets.erase(socket);
	socket->close();
	socket->deleteLater();	
}

/*! \brief Start reading from the socket.
 *
 * This slot is called when the client TCP socket emits a readyRead() signal,
 * i.e. when there is data to read.
 */
void RemoteControl::startRead()
{
	QTcpSocket *rc_socket = (QTcpSocket*)sender();
    while (rc_socket->canReadLine()) {
        char    buffer[1024] = {0};
        int     bytes_read;
        QString answer = "";

        bytes_read = rc_socket->readLine(buffer, 1024);
        if (bytes_read < 2)  // command + '\n'
            continue;

#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
        QStringList cmdlist = QString(buffer).trimmed().split(" ", QString::SkipEmptyParts);
#else
        QStringList cmdlist = QString(buffer).trimmed().split(" ", Qt::SkipEmptyParts);
#endif

        if (cmdlist.size() == 0)
            continue;

        QString cmd = cmdlist[0];
        if (cmd == "f")
            answer = cmd_get_freq();
        else if (cmd == "F") {
            answer = cmd_set_freq(cmdlist);
            initialized = true;
        }
        else if (cmd == "m")
            answer = cmd_get_mode();
        else if (cmd == "M")
            answer = cmd_set_mode(cmdlist);
        else if (cmd == "l")
            answer = cmd_get_level(cmdlist);
        else if (cmd == "L")
            answer = cmd_set_level(cmdlist);
        else if (cmd == "u")
            answer = cmd_get_func(cmdlist);
        else if (cmd == "U")
            answer = cmd_set_func(cmdlist);
        else if (cmd == "v")
            answer = cmd_get_vfo();
        else if (cmd == "V")
            answer = cmd_set_vfo(cmdlist);
        else if (cmd == "s")
            answer = cmd_get_split_vfo();
        else if (cmd == "S")
            answer = cmd_set_split_vfo();
        else if (cmd == "p")
            answer = cmd_get_param(cmdlist);
        else if (cmd == "_")
            answer = cmd_get_info();
        else if (cmd == "AOS")
            answer = cmd_AOS();
        else if (cmd == "LOS")
            answer = cmd_LOS();
        else if (cmd == "LNB_LO")
            answer = cmd_lnb_lo(cmdlist);
        else if (cmd == "\\chk_vfo")
            answer = QString("0\n");
        else if (cmd == "\\dump_state")
            answer = cmd_dump_state();
        else if (cmd == "\\get_powerstat")
            answer = QString("1\n");
        else if (cmd == "bookmark")
            answer = cmd_bookmark_add(cmdlist);
        else if (cmd == "rigsync")
            answer = cmd_rigsync(cmdlist);
        else if (cmd == "q" || cmd == "Q")
        {
            // q: close this connection, Q: also quit gqrx
            rc_sockets.erase(rc_socket);
            rc_socket->close();
            rc_socket->deleteLater();

            if (cmd == "Q")
                QCoreApplication::exit();
            return;
        }
        else
        {
            // print unknown command and respond with an error
            qWarning() << "Unknown remote command:" << cmdlist;
            answer = QString("RPRT 1\n");
        }
        
        qCDebug(remote) << "answer: " << answer;
        rc_socket->write(answer.toLatin1());
    }
}

/*! \brief Slot called when the receiver is tuned to a new frequency.
 *  \param freq The new frequency in Hz.
 *
 * Note that this is the frequency gqrx is receiving on, i.e. the
 * hardware frequency + the filter offset.
 */
void RemoteControl::setNewFrequency(qint64 freq)
{
    if (rc_freq == freq) return;        // we are already there
    rc_freq = freq;
#ifdef WITH_RIG_SYNC
    rig_sync->gqrxFrequencyChanged(freq);
#endif
}

/*! \brief Slot called when the filter offset is changed. */
void RemoteControl::setFilterOffset(qint64 freq)
{
    rc_filter_offset = freq;
}

/*! \brief Slot called when the LNB LO frequency has changed
 *  \param freq_mhz new LNB LO frequency in MHz
 */
void RemoteControl::setLnbLo(double freq_mhz)
{
    rc_lnb_lo_mhz = freq_mhz;
}

void RemoteControl::setBandwidth(qint64 bw)
{
    // we want to leave some margin
    bw_half = (qint64)(0.9f * (bw / 2.f));
}

/*! \brief Set signal level in dBFS. */
void RemoteControl::setSignalLevel(float level)
{
    signal_level = level;
}

/*! \brief Set demodulator (from mainwindow). */
void RemoteControl::setMode(int mode)
{
    rc_mode = mode;

    if (rc_mode == 0)
        audio_recorder_status = false;
#ifdef WITH_RIG_SYNC
    rig_sync->gqrxModeChanged(mode);
#endif
}

/*! \brief Set passband (from mainwindow). */
void RemoteControl::setPassband(int passband_lo, int passband_hi)
{
    rc_passband_lo = passband_lo;
    rc_passband_hi = passband_hi;
#ifdef WITH_RIG_SYNC
    rig_sync->gqrxPassbandChanged(passband_hi - passband_lo);
#endif
}

/* RigSyncGqrx: changes from the TS-890 take the same paths as the F / M / bookmark commands. */
void RemoteControl::rigTune(qint64 hz)
{
    setNewRemoteFreq(hz);
}

/*! \brief Mode and passband from the TS-890 sync (like the M command, but
 *  the mode is only re-selected when it changes, so gqrx keeps its filter). */
void RemoteControl::rigSetMode(int mode, int passband)
{
    if (mode != rc_mode)
    {
        rc_mode = mode;
        emit newMode(rc_mode);
        if (rc_mode == 0)
            audio_recorder_status = false;
    }
    if (passband > 0)
        emit newPassband(passband);
}

void RemoteControl::rigQuickMemory()
{
    addBookmark("Q", "temp");
}

void RemoteControl::rigPoweredOff()
{
    if (rig_sync_cfg.linkPower)
    {
        qInfo() << "TS-890 turned off - quitting gqrx";
        QCoreApplication::exit();
    }
}

/*! \brief New remote frequency received. */
void RemoteControl::setNewRemoteFreq(qint64 freq)
{
    qint64 delta = freq - rc_freq;
    qint64 bwh_eff = 0.95f * (float)bw_half;

    if (abs(delta) > bw_half)                // band jump
    {
        rc_filter_offset = 0;
        emit newFilterOffset(rc_filter_offset);
        emit newFrequency(freq);
        rc_freq = freq;
        return;
    }
    
    rc_filter_offset += delta;
    if ((rc_filter_offset >= 0 && (rc_filter_offset + rc_passband_hi < bwh_eff)) ||
        (rc_filter_offset <= 0 && rc_filter_offset + rc_passband_lo > -bwh_eff))
    {
        // move filter offset
        emit newFilterOffset(rc_filter_offset);
    }
    else if (abs(delta) > bwh_eff)
        {
        rc_filter_offset = 0;
        emit newFilterOffset(rc_filter_offset);
        emit newFrequency(freq);
        }
    else
    {
        // moving filter offset would push it too close to or beyond the edge
        // move it close to the center and adjust hardware freq
        if (rc_filter_offset < 0)
            rc_filter_offset = -0.8f * bwh_eff;
        else
            rc_filter_offset = 0.8f * bwh_eff;
        emit newFilterOffset(rc_filter_offset);
        emit newFrequency(freq);
    }

    rc_freq = freq;
}

/*! \brief Set squelch level (from mainwindow). */
void RemoteControl::setSquelchLevel(double level)
{
    squelch_level = level;
}

/*! \brief Set noiseflorr level (from mainwindow). */
void RemoteControl::setNoisefloor(double level)
{
    noisefloor = level;
}
/*! \brief Set audio gain (from mainwindow). */
void RemoteControl::setAudioGain(float gain)
{
    audio_gain = gain;
}

/*! \brief Set audio muted (from mainwindow). */
void RemoteControl::setAudioMuted(bool muted)
{
    is_audio_muted = muted;
}

/*! \brief Start audio recorder (from mainwindow). */
void RemoteControl::startAudioRecorder(QString unused)
{
    /* Check first if a demodulation mode is set. */
    if (rc_mode > 0)
        audio_recorder_status = true;
}

/*! \brief Stop audio recorder (from mainwindow). */
void RemoteControl::stopAudioRecorder()
{
    audio_recorder_status = false;
}

/*! \brief Start IQ recorder (from another window). */
void RemoteControl::startIqRecorder(QString unused1, QString unused2)
{
    iq_recorder_status = true;
}

/*! \brief Stop IQ recorder (from another window). */
void RemoteControl::stopIqRecorder()
{
    iq_recorder_status = false;
}

/*! \brief Set receiver status (from mainwindow). */
void RemoteControl::setReceiverStatus(bool enabled)
{
    receiver_running = enabled;
}

/*! \brief Set available gain settings (from mainwindow). */
void RemoteControl::setGainStages(gain_list_t &gain_list)
{
    gains = gain_list;
}

/*! \brief Set value for a specific gain setting (from DockInputCtl). */
bool RemoteControl::setGain(QString name, double gain)
{
    for(auto &g : gains)
    {
        if(name == QString::fromStdString(g.name))
        {
            if(gain != g.value) {
                g.value = gain;
                emit gainChanged(name, gain);
            }
            return true;
        }
    }
    return false;
}

/*! \brief Set RDS program identification (from RDS parser). */
void RemoteControl::rdsPI(QString program_id)
{
    rc_program_id = program_id;
}

/*! \brief Set RDS status (from RDS dock). */
void RemoteControl::setRDSstatus(bool enabled)
{
    rds_status = enabled;
    rc_program_id = "0000";
    rds_station = "";
    rds_radiotext = "";
}

/*! \brief Set RDS program service (station) name. */
void RemoteControl::setRdsStation(QString name)
{
    rds_station = name;
}

/*! \brief Set RDS Radiotext. */
void RemoteControl::setRdsRadiotext(QString text)
{
    rds_radiotext = text;
}


/*! \brief Convert mode string to enum (DockRxOpt::rxopt_mode_idx)
 *  \param mode The Hamlib rigctld compatible mode string
 *  \return An integer corresponding to the mode.
 *
 * Following mode strings are recognized: OFF, RAW, AM, AMS, FM, WFM,
 * WFM_ST, WFM_ST_OIRT, LSB, USB, CW, CWL, CWU.
 */
int RemoteControl::modeStrToInt(QString mode_str)
{
    int mode_int = -1;

    if (mode_str.compare("OFF", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_OFF;
    }
    else if (mode_str.compare("RAW", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_RAW;
    }
    else if (mode_str.compare("AM", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_AM;
    }
    else if (mode_str.compare("AMS", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_AM_SYNC;
    }
    else if (mode_str.compare("LSB", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_LSB;
    }
    else if (mode_str.compare("USB", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_USB;
    }
    else if (mode_str.compare("CWL", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_CWL;
        hamlib_compatible = false;
    }
    else if (mode_str.compare("CWR", Qt::CaseInsensitive) == 0)  // "CWR" : "CWL"
    {
        mode_int = DockRxOpt::MODE_CWL;
        hamlib_compatible = true;
    }
    else if (mode_str.compare("CWU", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_CWU;
        hamlib_compatible = false;
    }
    else if (mode_str.compare("CW", Qt::CaseInsensitive) == 0)  // "CW" : "CWU"
    {
        mode_int = DockRxOpt::MODE_CWU;
        hamlib_compatible = true;
    }
    else if (mode_str.compare("FM", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_NFM;
    }
    else if (mode_str.compare("WFM", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_WFM_MONO;
    }
    else if (mode_str.compare("WFM_ST", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_WFM_STEREO;
    }
    else if (mode_str.compare("WFM_ST_OIRT", Qt::CaseInsensitive) == 0)
    {
        mode_int = DockRxOpt::MODE_WFM_STEREO_OIRT;
    }
    return mode_int;
}

/*! \brief Convert mode enum to string.
 *  \param mode The mode ID c.f. DockRxOpt::rxopt_mode_idx
 *  \returns The mode string.
 */
QString RemoteControl::intToModeStr(int mode)
{
    QString mode_str;

    switch (mode)
    {
    case DockRxOpt::MODE_OFF:
        mode_str = "OFF";
        break;

    case DockRxOpt::MODE_RAW:
        mode_str = "RAW";
        break;

    case DockRxOpt::MODE_AM:
        mode_str = "AM";
        break;

    case DockRxOpt::MODE_AM_SYNC:
        mode_str = "AMS";
        break;

    case DockRxOpt::MODE_LSB:
        mode_str = "LSB";
        break;

    case DockRxOpt::MODE_USB:
        mode_str = "USB";
        break;

    case DockRxOpt::MODE_CWL:
        mode_str = (hamlib_compatible) ? "CWR" : "CWL";
        break;

    case DockRxOpt::MODE_CWU:
        mode_str = (hamlib_compatible) ? "CW" : "CWU";
        break;

    case DockRxOpt::MODE_NFM:
        mode_str = "FM";
        break;

    case DockRxOpt::MODE_WFM_MONO:
        mode_str = "WFM";
        break;

    case DockRxOpt::MODE_WFM_STEREO:
        mode_str = "WFM_ST";
        break;

    case DockRxOpt::MODE_WFM_STEREO_OIRT:
        mode_str = "WFM_ST_OIRT";
        break;

    default:
        mode_str = "ERR";
        break;
    }

    return mode_str;
}

/* Get frequency */
QString RemoteControl::cmd_get_freq() const
{
    if (!initialized) {
        // do not accept until 1st tim recevied from remote
        qWarning() << "remote not initialized";
        return QString("RPRT 1\n");
    }
    return QString("%1\n").arg(rc_freq);
}

/* Set new frequency */
QString RemoteControl::cmd_set_freq(QStringList cmdlist)
{
    bool ok;
    double freq = cmdlist.value(1, "ERR").toDouble(&ok);

    if (ok)
    {
        setNewRemoteFreq((qint64)freq);
        return QString("RPRT 0\n");
    }

    return QString("RPRT 1\n");
}

/* Get mode and passband */
QString RemoteControl::cmd_get_mode()
{
    if (!initialized) {
        // do not accept until 1st tim recevied from remote
        qWarning() << "remote not initialized";
        return QString("RPRT 1\n");
    }
    return QString("%1\n%2\n")
                   .arg(intToModeStr(rc_mode))
                   .arg(rc_passband_hi - rc_passband_lo);
}

/* Set mode and passband */
QString RemoteControl::cmd_set_mode(QStringList cmdlist)
{
    QString answer;
    QString cmd_arg = cmdlist.value(1, "");

    if (cmd_arg == "?")
        answer = QString("OFF RAW AM AMS LSB USB CWL CWR CWU CW FM WFM WFM_ST WFM_ST_OIRT\n");
    else
    {
        int mode = modeStrToInt(cmd_arg);
        if (mode == -1)
        {
            // invalid mode string
            answer = QString("RPRT 1\n");
        }
        else
        {
            rc_mode = mode;
            emit newMode(rc_mode);

            int passband = cmdlist.value(2, "0").toInt();
            if ( passband != 0 )
                emit newPassband(passband);

            if (rc_mode == 0)
                audio_recorder_status = false;

            answer = QString("RPRT 0\n");
        }
    }
    return answer;
}

/* Get level */
QString RemoteControl::cmd_get_level(QStringList cmdlist)
{
    QString answer;
    QString lvl = cmdlist.value(1, "");

    if (lvl == "?")
    {
        QStringList names;
        for(auto &g : gains)
            names.push_back(QString("%1_GAIN").arg(QString::fromStdString(g.name)));
        answer = QString("SQL STRENGTH AF %1\n").arg(names.join(" "));
    }
    else if (lvl.compare("STRENGTH", Qt::CaseInsensitive) == 0 || lvl.isEmpty())
    {
        answer = QString("%1\n").arg((double)signal_level, 0, 'f', 1);
    }
    else if (lvl.compare("SQL", Qt::CaseInsensitive) == 0)
    {
        answer = QString("%1\n").arg((double)squelch_level, 0, 'f', 1);
    }
    else if (lvl.compare("nf", Qt::CaseInsensitive) == 0)
    {
        answer = QString("%1\n").arg(noisefloor, 0, 'f', 1);
    }
    else if (lvl.compare("AF", Qt::CaseInsensitive) == 0)
    {
        answer = QString("%1\n").arg((double)audio_gain, 0, 'f', 1);
    }
    else if (lvl.endsWith("_GAIN"))
    {
        lvl.chop(5);
        answer = QString("RPRT 1\n");
        for(auto &g : gains)
        {
            if(lvl == QString::fromStdString(g.name))
            {
                answer = QString("%1\n").arg(g.value);
                break;
            }
        }
    }
    else
    {
        answer = QString("RPRT 1\n");
    }

    return answer;
}

/* Set level */
QString RemoteControl::cmd_set_level(QStringList cmdlist)
{
    QString answer;
    QString lvl = cmdlist.value(1, "");

    if (lvl == "?")
    {
        QStringList names;
        for(auto &g : gains)
            names.push_back(QString("%1_GAIN").arg(QString::fromStdString(g.name)));
        answer = QString("SQL AF %1\n").arg(names.join(" "));
    }
    else if (lvl.compare("SQL", Qt::CaseInsensitive) == 0)
    {
        bool ok;
        double squelch = cmdlist.value(2, "ERR").toDouble(&ok);
        if (ok)
        {
            answer = QString("RPRT 0\n");
            squelch_level = std::max<double>(-150, std::min<double>(0, squelch));
            emit newSquelchLevel(squelch_level);
        }
        else
        {
            answer = QString("RPRT 1\n");
        }
    }
    else if (lvl.compare("AF", Qt::CaseInsensitive) == 0)
    {
        bool ok;
        float new_audio_gain = cmdlist.value(2, "ERR").toFloat(&ok);
        if (ok)
        {
            answer = QString("RPRT 0\n");
            new_audio_gain = std::max<float>(-80.0f, std::min<float>(50.0f, new_audio_gain));
            emit newAudioGain(new_audio_gain);
        }
        else
        {
            answer = QString("RPRT 1\n");
        }
    }
    else if (lvl.endsWith("_GAIN"))
    {
        lvl.chop(5);

        bool ok;
        double gain = cmdlist.value(2, "ERR").toDouble(&ok);
        if (ok && setGain(lvl, gain))
            answer = QString("RPRT 0\n");
        else
            answer = QString("RPRT 1\n");
    }
    else
    {
        answer = QString("RPRT 1\n");
    }

    return answer;
}

/* Get function */
QString RemoteControl::cmd_get_func(QStringList cmdlist)
{
    QString answer;
    QString func = cmdlist.value(1, "");

    if (func == "?")
        answer = QString("RECORD IQRECORD DSP RDS MUTE\n");
    else if (func.compare("RECORD", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(audio_recorder_status);
    else if (func.compare("IQRECORD", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(iq_recorder_status);
    else if (func.compare("DSP", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(receiver_running);
    else if (func.compare("RDS", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(rds_status);
    else if (func.compare("MUTE", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(is_audio_muted ? '1' : '0');
    else
        answer = QString("RPRT 1\n");

    return answer;
}

/* Set function */
QString RemoteControl::cmd_set_func(QStringList cmdlist)
{
    bool ok;
    QString answer;
    QString func = cmdlist.value(1, "");
    int     status = cmdlist.value(2, "ERR").toInt(&ok);

    if (func == "?")
    {
        answer = QString("RECORD IQRECORD DSP RDS MUTE\n");
    }
    else if ((func.compare("RECORD", Qt::CaseInsensitive) == 0) && ok)
    {
        if (rc_mode == 0 || !receiver_running)
        {
            answer = QString("RPRT 1\n");
        }
        else
        {
            answer = QString("RPRT 0\n");
            audio_recorder_status = status;
            if (status)
                emit startAudioRecorderEvent();
            else
                emit stopAudioRecorderEvent();
        }
    }
    else if ((func.compare("IQRECORD", Qt::CaseInsensitive) == 0) && ok)
    {
        if (!receiver_running)
        {
            answer = QString("RPRT 1\n");
        }
        else
        {
            answer = QString("RPRT 0\n");
            iq_recorder_status = status;
            if (status)
                emit startIqRecorderEvent();
            else
                emit stopIqRecorderEvent();
        }
    }
    else if ((func.compare("DSP", Qt::CaseInsensitive) == 0) && ok)
    {
        if (status)
            emit dspChanged(true);
        else
            emit dspChanged(false);

        answer = QString("RPRT 0\n");
    }
    else if (func.compare("MUTE", Qt::CaseInsensitive) == 0)
    {
        if (status)
            emit newAudioMuted(true);
        else
            emit newAudioMuted(false);

        answer = QString("RPRT 0\n");
    }
    else if ((func.compare("RDS", Qt::CaseInsensitive) == 0) && ok)
    {
        if (status)
            emit newRDSmode(true);
        else
            emit newRDSmode(false);

        answer = QString("RPRT 0\n");
    }
    else
    {
        answer = QString("RPRT 1\n");
    }

    return answer;
}

/* Get parameter */
QString RemoteControl::cmd_get_param(QStringList cmdlist)
{
    QString answer;
    QString func = cmdlist.value(1, "");

    if (func == "?")
        answer = QString("RDS_PI RDS_PS_NAME RDS_RADIOTEXT\n");
    else if (func.compare("RDS_PI", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(rc_program_id);
    else if (func.compare("RDS_PS_NAME", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(rds_station);
    else if (func.compare("RDS_RADIOTEXT", Qt::CaseInsensitive) == 0)
        answer = QString("%1\n").arg(rds_radiotext);
    else
        answer = QString("RPRT 1\n");

    return answer;
}

/* Get current 'VFO' (fake, only for hamlib) */
QString RemoteControl::cmd_get_vfo() const
{
    return QString("VFOA\n");
};

/* Set 'VFO' (fake, only for hamlib) */
QString RemoteControl::cmd_set_vfo(QStringList cmdlist)
{
    QString cmd_arg = cmdlist.value(1, "");
    QString answer;

    if (cmd_arg == "?")
        answer = QString("VFOA\n");
    else if (cmd_arg == "VFOA")
        answer = QString("RPRT 0\n");
    else
        answer = QString("RPRT 1\n");

    return answer;
};

/* Get 'Split' mode (fake, only for hamlib) */
QString RemoteControl::cmd_get_split_vfo() const
{
    return QString("0\nVFOA\n");
};

/* Set 'Split' mode (fake, only for hamlib) */
QString RemoteControl::cmd_set_split_vfo()
{
    return QString("RPRT 1\n");
}

/* Get info */
QString RemoteControl::cmd_get_info() const
{
    return QString("Gqrx %1\n").arg(version_string);
};

/* Gpredict / Gqrx specific command: AOS - satellite AOS event */
QString RemoteControl::cmd_AOS()
{
    if (rc_mode > 0 && receiver_running)
    {
        emit startAudioRecorderEvent();
        audio_recorder_status = true;
    }
    return QString("RPRT 0\n");
}

/* Gpredict / Gqrx specific command: LOS - satellite LOS event */
QString RemoteControl::cmd_LOS()
{
    emit stopAudioRecorderEvent();
    audio_recorder_status = false;
    return QString("RPRT 0\n");
}

/* Set the LNB LO value */
QString RemoteControl::cmd_lnb_lo(QStringList cmdlist)
{
    if(cmdlist.size() == 2)
    {
        bool ok;
        qint64 freq = cmdlist[1].toLongLong(&ok);

        if (ok)
        {
            rc_lnb_lo_mhz = freq / 1e6;
            emit newLnbLo(rc_lnb_lo_mhz);
            return QString("RPRT 0\n");
        }

        return QString("RPRT 1\n");
    }
    else
    {
        return QString("%1\n").arg((qint64)(rc_lnb_lo_mhz * 1e6));
    }
}

/* add a bookmakr */
QString RemoteControl::cmd_bookmark_add(QStringList cmdlist)
{
    if(cmdlist.size() != 3)
        return QString("RPRT 1\n");

    addBookmark(cmdlist[1], cmdlist[2]);
    return QString("RPRT 0\n");
}

/*! \brief Bookmark the current frequency, passband and mode. */
void RemoteControl::addBookmark(QString name, QString tag)
{
    BookmarkInfo bookmark;
    bookmark.name = name;
    bookmark.frequency = rc_freq;
    bookmark.bandwidth = rc_passband_hi - rc_passband_lo;
    bookmark.modulation = intToModeStr(rc_mode);
    bookmark.tags.append(Bookmarks::Get().findOrAddTag(tag));

    Bookmarks::Get().add(bookmark);
    emit bookmarksChanged(true);
}

/*! \brief TS-890 sync: rigsync [status|on|off] */
QString RemoteControl::cmd_rigsync(QStringList cmdlist)
{
    const QString arg = cmdlist.value(1, "status").toLower();
    if (arg == "status")
        return rigSyncStatus() + "\n";
    if ((arg == "on" || arg == "off") && rigSyncAvailable())
    {
        RigSyncConfig cfg = rig_sync_cfg;
        cfg.enabled = (arg == "on");
        setRigSyncConfig(cfg);
        return QString("RPRT 0\n");
    }
    return QString("RPRT 1\n");
}

/*
 * '\dump_state' used by hamlib clients, e.g. xdx, fldigi, rigctl and etc
 * More info:
 *  https://github.com/N0NB/hamlib/blob/master/include/hamlib/rig.h (bit fields)
 *  https://github.com/N0NB/hamlib/blob/master/dummy/netrigctl.c
 */
QString RemoteControl::cmd_dump_state() const
{
    return QString(
        /* rigctl protocol version */
        "0\n"
        /* rigctl model */
        "2\n"
        /* ITU region */
        "1\n"
        /* RX/TX frequency ranges
         * start, end, modes, low_power, high_power, vfo, ant
         *  start/end - Start/End frequency [Hz]
         *  modes - Bit field of RIG_MODE's (AM|AMS|CW|CWR|USB|LSB|FM|WFM)
         *  low_power/high_power - Lower/Higher RF power in mW,
         *                         -1 for no power (ie. rx list)
         *  vfo - VFO list equipped with this range (RIG_VFO_A)
         *  ant - Antenna list equipped with this range, 0 means all
         *  FIXME: limits can be gets from receiver::get_rf_range()
         */
        "0.000000 10000000000.000000 0x2ef -1 -1 0x1 0x0\n"
        /* End of RX frequency ranges. */
        "0 0 0 0 0 0 0\n"
        /* End of TX frequency ranges. The Gqrx is receiver only. */
        "0 0 0 0 0 0 0\n"
        /* Tuning steps: modes, tuning_step */
        "0xef 1\n"
        "0xef 0\n"
        /* End of tuning steps */
        "0 0\n"
        /* Filter sizes: modes, width
         * FIXME: filter can be gets from filter_preset_table
         */
        "0x82 500\n"    /* CW | CWR normal */
        "0x82 200\n"    /* CW | CWR narrow */
        "0x82 2000\n"   /* CW | CWR wide */
        "0x221 10000\n" /* AM | AMS | FM normal */
        "0x221 5000\n"  /* AM | AMS | FM narrow */
        "0x221 20000\n" /* AM | AMS | FM wide */
        "0x0c 2700\n"   /* SSB normal */
        "0x0c 1400\n"   /* SSB narrow */
        "0x0c 3900\n"   /* SSB wide */
        "0x40 160000\n" /* WFM normal */
        "0x40 120000\n" /* WFM narrow */
        "0x40 200000\n" /* WFM wide */
        /* End of filter sizes  */
        "0 0\n"
        /* max_rit  */
        "0\n"
        /* max_xit */
        "0\n"
        /* max_ifshift */
        "0\n"
        /* Announces (bit field list) */
        "0\n" /* RIG_ANN_NONE */
        /* Preamp list in dB, 0 terminated */
        "0\n"
        /* Attenuator list in dB, 0 terminated */
        "0\n"
        /* Bit field list of get functions */
        "0\n" /* RIG_FUNC_NONE */
        /* Bit field list of set functions */
        "0\n" /* RIG_FUNC_NONE */
        /* Bit field list of get level */
        "0x40000020\n" /* RIG_LEVEL_SQL | RIG_LEVEL_STRENGTH */
        /* Bit field list of set level */
        "0x20\n"       /* RIG_LEVEL_SQL */
        /* Bit field list of get parm */
        "0\n" /* RIG_PARM_NONE */
        /* Bit field list of set parm */
        "0\n" /* RIG_PARM_NONE */);
}
