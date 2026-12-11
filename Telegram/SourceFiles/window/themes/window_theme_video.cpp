/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "window/themes/window_theme_video.h"

#include "base/random.h"
#include "boxes/background_preview_box.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_wall_paper.h"
#include "lang/lang_keys.h"
#include "media/clip/media_clip_reader.h"
#include "media/streaming/media_streaming_common.h"
#include "media/streaming/media_streaming_document.h"
#include "media/streaming/media_streaming_instance.h"
#include "media/streaming/media_streaming_loader_local.h"
#include "media/streaming/media_streaming_player.h"
#include "settings.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/image/image.h"
#include "ui/image/image_prepare.h"
#include "ui/painter.h"
#include "window/window_session_controller.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>

namespace Window::Theme {
namespace {

constexpr auto kPauseTimeout = crl::time(500);
constexpr auto kMinRepaintDelay = crl::time(25);
constexpr auto kBlurredSide = 360;
constexpr auto kBlurRadius = 10;

[[nodiscard]] QString VideosFolder() {
	return cWorkingDir() + u"tdata/wallpaper_video/"_q;
}

[[nodiscard]] QString VideoNamePrefix(bool nightMode) {
	return nightMode ? u"night_"_q : u"day_"_q;
}

} // namespace

const QStringList &VideoWallPaperExtensions() {
	static const auto result = QStringList{
		u".mp4"_q,
		u".m4v"_q,
		u".mov"_q,
		u".mkv"_q,
		u".webm"_q,
	};
	return result;
}

bool IsVideoWallPaperFile(const QString &path) {
	return ranges::any_of(VideoWallPaperExtensions(), [&](
			const QString &extension) {
		return path.endsWith(extension, Qt::CaseInsensitive);
	});
}

QString VideoWallPaperPath(const Data::WallPaper &paper) {
	const auto path = paper.videoPath();
	return path.isEmpty()
		? QString()
		: QDir(VideosFolder()).absoluteFilePath(path);
}

void PreviewVideoWallPaper(
		not_null<SessionController*> controller,
		const QString &path) {
	const auto weak = base::make_weak(controller);
	crl::async([=] {
		using Video = Ui::PreparedFileInformation::Video;
		auto info = Media::Clip::PrepareForSending(path, QByteArray());
		const auto video = std::get_if<Video>(&info.media);
		auto image = video ? video->thumbnail : QImage();
		crl::on_main(weak, [=, image = std::move(image)]() mutable {
			const auto strong = weak.get();
			if (image.isNull()) {
				strong->showToast(tr::lng_edit_media_invalid_file(tr::now));
				return;
			}
			auto paper = Data::CustomWallPaper().withVideoPath(path);
			paper.setLocalImageAsThumbnail(
				std::make_shared<Image>(std::move(image)));
			strong->show(Box<BackgroundPreviewBox>(strong, paper));
		});
	});
}

QString ImportVideoWallPaper(const QString &path, bool nightMode) {
	const auto folder = VideosFolder();
	const auto name = VideoNamePrefix(nightMode)
		+ QString::number(base::RandomValue<uint64>(), 16)
		+ '.'
		+ QFileInfo(path).suffix().toLower();
	return (QDir().mkpath(folder) && QFile::copy(path, folder + name))
		? name
		: QString();
}

void RemoveUnusedVideoWallPapers(
		const Data::WallPaper &current,
		bool nightMode) {
	const auto folder = QDir(VideosFolder());
	const auto names = folder.entryList(
		{ VideoNamePrefix(nightMode) + '*' },
		QDir::Files);
	for (const auto &name : names) {
		if (name != current.videoPath()) {
			QFile::remove(folder.filePath(name));
		}
	}
}

VideoBackground::VideoBackground(const QString &path) {
	using namespace Media::Streaming;

	auto loader = MakeFileLoader(path);
	if (loader->size() <= 0) {
		return;
	}
	_instance = std::make_unique<Instance>(
		std::make_shared<Document>(std::move(loader)),
		nullptr);
	_instance->lockPlayer();
	_instance->player().updates(
	) | rpl::on_next_error([=](Update &&update) {
		handleUpdate(std::move(update));
	}, [=](Error &&) {
		crl::on_main(base::make_weak(this), [=] { handleError(); });
	}, _instance->lifetime());

	_instance->play({
		.mode = Mode::Video,
		.hwAllowed = Core::App().settings().hardwareAcceleratedVideo(),
		.loop = true,
	});
}

VideoBackground::~VideoBackground() = default;

void VideoBackground::setBlurred(bool blurred) {
	if (_blurred != blurred) {
		_blurred = blurred;
		_blurredFrame = QImage();
		_blurredFrameIndex = -1;
	}
}

void VideoBackground::keepPlaying() {
	_playTill = crl::now() + kPauseTimeout;
	if (_instance && _instance->active() && _instance->paused()) {
		_instance->resume();
	}
}

bool VideoBackground::paint(QPainter &p, QSize fill, bool tile) {
	if (fill.isEmpty()
		|| !_instance
		|| !_instance->player().ready()
		|| _instance->player().videoSize().isEmpty()) {
		return false;
	}
	const auto ratio = style::DevicePixelRatio();
	const auto video = _instance->player().videoSize();
	const auto full = tile ? video : (fill * ratio);
	const auto outer = _blurred
		? full.scaled(
			kBlurredSide,
			kBlurredSide,
			Qt::KeepAspectRatio).expandedTo({ 1, 1 })
		: full;
	auto request = Media::Streaming::FrameRequest();
	request.resize = video.scaled(outer, Qt::KeepAspectRatioByExpanding);
	request.outer = outer;
	const auto frame = _instance->frameWithInfo(request);
	if (frame.image.isNull()) {
		return false;
	} else if (_blurred
		&& (_blurredFrameIndex != frame.index
			|| _blurredFrame.size() != outer)) {
		_blurredFrameIndex = frame.index;
		_blurredFrame = Images::BlurLargeImage(
			frame.image.copy(),
			kBlurRadius);
	}
	const auto &image = _blurred ? _blurredFrame : frame.image;
	const auto part = (full / ratio).expandedTo({ 1, 1 });
	const auto hq = PainterHighQualityEnabler(p);
	for (auto y = 0; y < fill.height(); y += part.height()) {
		for (auto x = 0; x < fill.width(); x += part.width()) {
			p.drawImage(QRect(QPoint(x, y), part), image);
		}
	}
	return true;
}

rpl::producer<> VideoBackground::repaints() const {
	return _repaints.events();
}

void VideoBackground::handleUpdate(Media::Streaming::Update &&update) {
	using namespace Media::Streaming;

	if (v::is<Information>(update.data)) {
		_repaints.fire({});
	} else if (v::is<UpdateVideo>(update.data)) {
		const auto now = crl::now();
		if (now >= _playTill) {
			_instance->pause();
		} else if (now >= _nextRepaint) {
			_nextRepaint = now + kMinRepaintDelay;
			_repaints.fire({});
		}
	}
}

void VideoBackground::handleError() {
	_instance = nullptr;
	_repaints.fire({});
}

} // namespace Window::Theme
