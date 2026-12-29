/*
 * ZacOS 9 JA Live USB: the window of the 12-inch MacBooks' live system
 * (iso-macbook12), opened once its desktop is up. Runs macbook12-check and
 * shows its results as they come, plays a tone on either side, and opens the
 * installer. That image is Japanese only, as macbook12-check's words are, so
 * the text here is too.
 *
 * ZACOS9_LIVE_CHECK, ZACOS9_LIVE_PLAYER, ZACOS9_LIVE_INSTALLER,
 * ZACOS9_PACTL and ZACOS9_LIVE_MODEL replace the programs and the model's
 * name, for tests.
 */
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>
#include <QtEndian>
#include <cmath>
#include <memory>
#include <vector>

#include "panelkit.h"
#include "pixels.h"
#include "tr.h"

namespace {

constexpr int W = 520, M = 16, ROW = 19;
constexpr int LIST_Y = 82, ROWS = 11, LIST_H = ROWS * ROW + 10;
constexpr int SOUND_Y = LIST_Y + LIST_H + 18, SOUND_H = 92;
constexpr int BTN_Y = SOUND_Y + SOUND_H + 16, H = BTN_Y + PL_BUTTON_H + 14;
constexpr uint32_t FACE = GRAY(0xD);

QString program(const char *env, const char *fallback) {
	return qEnvironmentVariable(env, QString::fromUtf8(fallback));
}

struct Result {
	QChar mark; /* ○ works, × doesn't, ― to try by hand */
	QString what, detail;
};

/* 0.7 s of a soft tone, one side or both. `level` is its top, 0 to 1. */
QByteArray tone(bool left, bool right, double level) {
	constexpr int RATE = 48000, N = RATE * 7 / 10, FADE = RATE / 25;
	QByteArray wav("RIFF\0\0\0\0WAVEfmt \x10\0\0\0\1\0\2\0\0\0\0\0\0\0\0\0\4\0\x10\0data\0\0\0\0", 44);
	auto put = [&wav](int at, quint32 v) { qToLittleEndian(v, wav.data() + at); };
	put(4, 36 + N * 4);
	put(24, RATE);
	put(28, RATE * 4);
	put(40, N * 4);
	wav.reserve(44 + N * 4);
	for (int i = 0; i < N; i++) {
		const double fade = std::min({ 1.0, double(i) / FADE, double(N - i) / FADE });
		const double t = double(i) / RATE;
		const double v = level * fade * (0.75 * std::sin(2 * M_PI * 880 * t) + 0.25 * std::sin(2 * M_PI * 1320 * t));
		for (const bool on : { left, right }) {
			const qint16 s = on ? qint16(v * 32767) : 0;
			char b[2];
			qToLittleEndian(s, b);
			wav.append(b, 2);
		}
	}
	return wav;
}

class LiveUsb : public QWidget {
public:
	LiveUsb() {
		setWindowTitle("ZacOS 9 JA Live USB");
		setFixedSize(W, H);
		QFile f("/sys/class/dmi/id/product_name");
		m_model = qEnvironmentVariable("ZACOS9_LIVE_MODEL");
		if (m_model.isEmpty() && f.open(QIODevice::ReadOnly)) {
			m_model = QString::fromUtf8(f.readAll()).trimmed();
		}

		const int by = SOUND_Y + 22;
		m_left = PanelButton("左", QRect(M + 14, by, 58, PL_BUTTON_H));
		m_right = PanelButton("右", QRect(M + 14 + 68, by, 58, PL_BUTTON_H));
		m_both = PanelButton("両方", QRect(M + 14 + 136, by, 58, PL_BUTTON_H));
		m_left.clicked = [this] { play(true, false); };
		m_right.clicked = [this] { play(false, true); };
		m_both.clicked = [this] { play(true, true); };
		m_volume.pos = QPoint(M + 290, by);
		m_volume.width = 170;
		m_volume.steps = 21;
		m_volume.changed = [this](int v) {
			run(m_pactl, { "set-sink-volume", "@DEFAULT_SINK@", QString::number(v * 5) + "%" });
		};

		m_again = PanelButton("もう一度調べる", QRect(M, BTN_Y, 126, PL_BUTTON_H));
		m_again.clicked = [this] { check(); };
		m_open = PanelButton("記録を見る", QRect(M + 138, BTN_Y, 104, PL_BUTTON_H));
		m_open.enabled = false;
		m_open.clicked = [this] { openReport(); };
		m_install = PanelButton("インストール…", QRect(W - M - 126, BTN_Y, 126, PL_BUTTON_H));
		m_install.clicked = [this] { run(program("ZACOS9_LIVE_INSTALLER", "zacos9-installer"), {}); };

		/* The output and its volume, as they change (headphones, the
		 * volume keys). */
		m_soon.setSingleShot(true);
		m_soon.setInterval(150);
		connect(&m_soon, &QTimer::timeout, this, [this] { readOutput(); });
		connect(&m_events, &QProcess::readyReadStandardOutput, this, [this] {
			if (m_events.readAllStandardOutput().contains("sink") || !m_known) {
				m_soon.start();
			}
		});
		m_events.start(m_pactl, { "subscribe" });
		readOutput();
		check();
	}

	~LiveUsb() override {
		for (QProcess *p : { &m_events, &m_check }) {
			p->disconnect(this);
			p->kill();
			p->waitForFinished(500);
		}
	}

protected:
	void paintEvent(QPaintEvent *) override {
		Pixels px(W, H);
		pl_canvas *c = &px.c;
		pl_fill(c, 0, 0, W - 1, H - 1, FACE);
		panelText(c, model(), M, 26);
		panelText(c, "USBメモリから動いています。内蔵のディスクには、何も書き込んでいません。", M, 47, PL_FONT_VIEWS);
		panelText(c, m_checking ? "各部を調べています…" : m_summary, M, 68, PL_FONT_VIEWS);

		pl_fill(c, M, LIST_Y, W - M - 1, LIST_Y + LIST_H - 1, C_BLACK);
		pl_fill(c, M + 1, LIST_Y + 1, W - M - 2, LIST_Y + LIST_H - 2, C_WHITE);
		for (size_t i = 0; i < m_results.size() && i < ROWS; i++) {
			const Result &r = m_results[i];
			const int y = LIST_Y + 5 + int(i) * ROW;
			mark(c, M + 11, y + 4, r.mark);
			panelText(c, r.what, M + 30, y + 14, PL_FONT_VIEWS);
			panelText(c, r.detail, M + 166, y + 14, PL_FONT_VIEWS, C_BLACK, W - 2 * M - 176);
		}

		panelGroup(c, M, SOUND_Y, W - M - 1, SOUND_Y + SOUND_H - 1, "音の確認", FACE);
		for (const PanelButton *b : { &m_left, &m_right, &m_both }) {
			b->paint(c);
		}
		panelLabel(c, "音量", M + 278, SOUND_Y + 22 + 14);
		m_volume.paint(c);
		panelText(c, m_output, M + 14, SOUND_Y + 62, PL_FONT_VIEWS);
		panelText(c, m_model == "MacBook8,1"
			? "スピーカーから音が出ないときは、「システム終了」で一度電源を切ってから起動してください。"
			: "イヤホンを挿すと、音の出る先がイヤホンに変わります。",
			M + 14, SOUND_Y + 80, PL_FONT_VIEWS);

		for (const PanelButton *b : { &m_again, &m_open, &m_install }) {
			b->paint(c);
		}
		QPainter p(this);
		px.blit(p);
	}

	void mousePressEvent(QMouseEvent *e) override {
		const QPoint at = e->position().toPoint();
		for (PanelButton *b : all()) {
			if (b->press(at)) {
				break;
			}
		}
		m_volume.press(at);
		update();
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		const QPoint at = e->position().toPoint();
		for (PanelButton *b : all()) {
			b->move(at);
		}
		m_volume.move(at);
		update();
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		const QPoint at = e->position().toPoint();
		for (PanelButton *b : all()) {
			if (b->release(at)) {
				break;
			}
		}
		m_volume.release(at);
		update();
	}
	void keyPressEvent(QKeyEvent *e) override {
		if (e->key() == Qt::Key_W && (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
			close();
		}
	}

private:
	QString m_model, m_summary, m_output = "出力先を調べています…", m_report;
	const QString m_pactl = program("ZACOS9_PACTL", "pactl");
	std::vector<Result> m_results;
	bool m_checking = false, m_known = false;
	QByteArray m_buffer;
	QProcess m_check, m_events;
	QTimer m_soon;
	QTemporaryDir m_dir;
	PanelButton m_left, m_right, m_both, m_again, m_open, m_install;
	PanelSlider m_volume;

	std::vector<PanelButton *> all() {
		return { &m_left, &m_right, &m_both, &m_again, &m_open, &m_install };
	}

	QString model() const {
		const QString year = m_model == "MacBook8,1" ? "2015" : m_model == "MacBook9,1" ? "2016"
			: m_model == "MacBook10,1" ? "2017" : QString();
		return year.isEmpty() ? QString("このコンピュータ（%1）は、12 インチの MacBook ではないようです").arg(m_model)
			: QString("MacBook（12インチ、%1）で動いています").arg(year);
	}

	void run(const QString &name, const QStringList &args) {
		QProcess::startDetached(name, args);
	}

	static void mark(pl_canvas *c, int x, int y, QChar m) {
		if (m == QChar(0x25CB)) { /* a green disc */
			static const int in[] = { 3, 1, 1, 0, 0, 0, 0, 1, 1, 3 };
			for (int i = 0; i < 10; i++) {
				pl_fill(c, x + in[i], y + i, x + 9 - in[i], y + i, 0xFF008800);
			}
		} else if (m == QChar(0x00D7)) { /* an orange triangle */
			for (int i = 0; i < 10; i++) {
				pl_fill(c, x + 4 - i / 2, y + i, x + 5 + i / 2, y + i, 0xFFDD6600);
			}
		} else { /* a grey bar */
			pl_fill(c, x, y + 4, x + 9, y + 5, GRAY(0x8));
		}
	}

	void check() {
		if (m_checking) {
			return;
		}
		m_checking = true;
		m_results.clear();
		m_buffer.clear();
		m_again.enabled = m_open.enabled = false;
		m_check.disconnect(this);
		connect(&m_check, &QProcess::readyReadStandardOutput, this, [this] {
			m_buffer += m_check.readAllStandardOutput();
			for (int end; (end = int(m_buffer.indexOf('\n'))) >= 0; m_buffer.remove(0, end + 1)) {
				line(QString::fromUtf8(m_buffer.left(end)));
			}
			update();
		});
		connect(&m_check, &QProcess::finished, this, [this] { checked(); });
		connect(&m_check, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
			if (e == QProcess::FailedToStart) {
				checked();
			}
		});
		m_check.start(program("ZACOS9_LIVE_CHECK", "macbook12-check"), QStringList());
		update();
	}

	void line(const QString &s) {
		static const QRegularExpression result("^([○×―]) ([^:]+)(?:: (.*))?$");
		static const QRegularExpression report("^くわしい記録: (.*) の (macbook-\\S+\\.txt)$");
		if (const auto m = result.match(s); m.hasMatch()) {
			const QChar k = m.captured(1).at(0);
			QString detail = m.captured(3);
			if (detail.isEmpty()) {
				detail = k == QChar(0x25CB) ? "使えます" : "使えません";
			}
			/* The report's words, as this window's readers would say them. */
			QString what = m.captured(2);
			static const std::pair<const char *, const char *> words[] = {
				{ "disconnected", "未接続" }, { "connected", "接続中" }, { "Not charging", "充電停止中" },
				{ "Discharging", "電池で動作中" }, { "Charging", "充電中" }, { "Full", "満充電" },
			};
			for (const auto &[from, to] : words) {
				detail.replace(from, QString::fromUtf8(to));
			}
			static const QRegularExpression celsius("、-?\\d+℃$"); /* no room; the report has it */
			detail.remove(celsius);
			if (what == "スピーカーのドライバ" && k == QChar(0x25CB)) {
				what = "スピーカー";
				detail = "下の「音の確認」で鳴らしてください";
			} else if (what == "スリープ") {
				detail = "ふたを閉じて開き、元に戻るか試してください";
			} else if (what == "カメラ" && k == QChar(0x00D7)) {
				detail = "Linux のドライバがないため使えません";
			}
			m_results.push_back({ k, what, detail });
		} else if (const auto r = report.match(s); r.hasMatch()) {
			QString dir = r.captured(1);
			m_summary = QString("記録を保存しました：%1").arg(dir);
			m_report = dir.startsWith('/') ? dir + "/" + r.captured(2) : r.captured(2);
		}
	}

	/* On the USB memory, the report has only its name until its partition is
	 * found: macbook12-check mounts that just to write, and at login the
	 * Finder may not have mounted it yet. */
	void openReport() {
		QString path = m_report;
		for (int tries = 0; !path.startsWith('/') && tries < 2; tries++) {
			if (tries == 1) {
				QProcess::execute("udisksctl", { "mount", "--no-user-interaction", "-b", "/dev/disk/by-label/ZAC-REPORT" });
			}
			for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
				if (v.rootPath().endsWith("/ZAC-REPORT")) {
					path = v.rootPath() + "/" + m_report;
				}
			}
		}
		if (QFile::exists(path)) {
			run("xdg-open", { path });
		} else {
			m_summary = "記録を開けませんでした。USBメモリの ZAC-REPORT を見てください。";
			update();
		}
	}

	void checked() {
		m_checking = false;
		if (m_results.empty()) {
			m_summary = "調べられませんでした。「もう一度調べる」を押してください。";
		}
		m_again.enabled = true;
		m_open.enabled = !m_report.isEmpty();
		update();
	}

	void readOutput() {
		auto *p = new QProcess(this);
		QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
		env.insert("LC_ALL", "C");
		p->setProcessEnvironment(env);
		connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
			if (e == QProcess::FailedToStart) {
				p->deleteLater();
			}
		});
		connect(p, &QProcess::finished, this, [this, p] {
			const QString out = QString::fromUtf8(p->readAllStandardOutput());
			p->deleteLater();
			const QString sink = out.section('\n', 0, 0);
			static const QRegularExpression percent("(\\d+)%");
			const auto m = percent.match(out);
			m_known = m.hasMatch();
			QString where = "見つかりません";
			if (m_known) {
				where = sink.contains("headphones") ? "イヤホン" : sink.contains("speaker") ? "スピーカー"
					: sink.contains("hdmi") ? "外部ディスプレイ" : sink.startsWith("bluez") ? "Bluetooth" : "そのほか";
				if (!m_volume.dragging) {
					m_volume.value = qBound(0, (m.captured(1).toInt() + 2) / 5, 20);
				}
				m_percent = m.captured(1).toInt();
				if (out.contains("Mute: yes")) {
					where += "（消音中）";
				}
			}
			m_output = "音の出る先：" + where;
			for (PanelButton *b : { &m_left, &m_right, &m_both }) {
				b->enabled = m_known;
			}
			m_volume.enabled = m_known;
			update();
		});
		p->start("sh", { "-c", "\"$0\" get-default-sink && \"$0\" get-sink-volume @DEFAULT_SINK@ && "
			"\"$0\" get-sink-mute @DEFAULT_SINK@", m_pactl });
	}

	/* A soft tone, and no louder than at 40% however far up the volume is:
	 * the first sound of a computer nobody has heard yet, perhaps in
	 * someone's ears. (PipeWire's volume is cubic.) */
	void play(bool left, bool right) {
		const double over = m_percent > 40 ? std::pow(40.0 / m_percent, 3) : 1;
		const QString path = m_dir.filePath(left && right ? "both.wav" : left ? "left.wav" : "right.wav");
		QFile f(path);
		if (f.open(QIODevice::WriteOnly)) {
			f.write(tone(left, right, 0.25 * over));
			f.close();
			run(program("ZACOS9_LIVE_PLAYER", "pw-play"), { path });
		}
	}
	int m_percent = 100;
};

} // namespace

int main(int argc, char *argv[]) {
	/* The compositor draws every window frame; Qt must not add its own. */
	qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");
	QApplication app(argc, argv);
	zacos9_i18n_init();
	QApplication::setApplicationName("ZacOS 9 JA Live USB");
	QGuiApplication::setDesktopFileName("zacos9-live-usb");
	LiveUsb w;
	w.show();
	return app.exec();
}
