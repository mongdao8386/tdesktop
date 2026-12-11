/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/weak_ptr.h"
#include "ui/chat/chat_theme.h"

namespace Data {
class WallPaper;
} // namespace Data

namespace Media::Streaming {
class Instance;
struct Update;
} // namespace Media::Streaming

namespace Window {
class SessionController;
} // namespace Window

namespace Window::Theme {

[[nodiscard]] const QStringList &VideoWallPaperExtensions();
[[nodiscard]] bool IsVideoWallPaperFile(const QString &path);
[[nodiscard]] QString VideoWallPaperPath(const Data::WallPaper &paper);
void PreviewVideoWallPaper(
	not_null<SessionController*> controller,
	const QString &path);

// Copies the file to the working folder, thread-safe. Empty on failure.
[[nodiscard]] QString ImportVideoWallPaper(
	const QString &path,
	bool nightMode);
void RemoveUnusedVideoWallPapers(
	const Data::WallPaper &current,
	bool nightMode);

class VideoBackground final
	: public Ui::ChatThemeVideo
	, public base::has_weak_ptr {
public:
	explicit VideoBackground(const QString &path);
	~VideoBackground();

	void setBlurred(bool blurred);

	void keepPlaying() override;
	[[nodiscard]] bool paint(QPainter &p, QSize fill, bool tile) override;
	[[nodiscard]] rpl::producer<> repaints() const override;

private:
	void handleUpdate(Media::Streaming::Update &&update);
	void handleError();

	std::unique_ptr<Media::Streaming::Instance> _instance;
	QImage _blurredFrame;
	int _blurredFrameIndex = -1;
	crl::time _playTill = 0;
	crl::time _nextRepaint = 0;
	bool _blurred = false;

	rpl::event_stream<> _repaints;

};

} // namespace Window::Theme
