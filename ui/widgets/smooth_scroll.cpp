// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "ui/widgets/smooth_scroll.h"

#include "base/options.h"

#include <QtGui/QWheelEvent>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>
#include <algorithm>
#include <cmath>

namespace Ui {

const char kOptionSmoothWheelScroll[] = "smooth-wheel-scroll";

namespace {

constexpr auto kMinDuration = crl::time(50);
constexpr auto kMaxDuration = crl::time(160);
constexpr auto kDurationToIntervalRatio = 2.0;
constexpr auto kInitialStepOffset = crl::time(8);
constexpr auto kDefaultSlope = 2.4;
constexpr auto kMaxSlope = 3.0;
constexpr auto kExternalShiftThreshold = 2;

base::options::toggle OptionSmoothWheelScroll({
	.id = kOptionSmoothWheelScroll,
	.name = "Smooth mouse wheel scrolling",
	.description = "Animate discrete mouse wheel notches instead of jumping.",
	.defaultValue = false,
});

[[nodiscard]] bool DiscreteWheel(not_null<QWheelEvent*> e) {
	if (e->phase() != Qt::NoScrollPhase) {
		return false;
	} else if (e->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) {
		return false;
	}
	const auto delta = e->angleDelta();
	return (std::abs(delta.y()) >= int(QWheelEvent::DefaultDeltasPerStep))
		&& (std::abs(delta.y()) > std::abs(delta.x()));
}

} // namespace

SmoothScroll::SmoothScroll(
	not_null<QWidget*> widget,
	Fn<int()> position,
	Fn<void(int)> move)
: _widget(widget)
, _position(std::move(position))
, _move(std::move(move)) {
	_animation.init([=](crl::time now) { step(now); });
}

SmoothScroll::~SmoothScroll() {
	stopScheduling();
}

bool SmoothScroll::eventFilter(QObject *watched, QEvent *e) {
	if (watched == _window && e->type() == QEvent::UpdateRequest) {
		const auto weak = QPointer<QObject>(this);
		const auto window = _window;
		step(crl::now());
		if (weak && _active && _window == window && window) {
			window->requestUpdate();
		}
		return true;
	}
	return false;
}

void SmoothScroll::startScheduling() {
	if (const auto top = _widget->window()) {
		if (const auto window = top->windowHandle()) {
			if (_window != window) {
				if (_window) {
					_window->removeEventFilter(this);
				}
				_window = window;
				_window->installEventFilter(this);
			}
			_animation.stop();
			_window->requestUpdate();
			return;
		}
	}
	if (!_animation.animating()) {
		_animation.start();
	}
}

void SmoothScroll::stopScheduling() {
	_animation.stop();
	if (_window) {
		_window->removeEventFilter(this);
		_window = nullptr;
	}
}

float64 SmoothScroll::velocityAt(float64 t) const {
	if (_duration <= 0) {
		return 0.;
	}
	const auto t2 = t * t;
	const auto diff = float64(_target - _from);
	return ((6. * t - 6. * t2) * diff + (3. * t2 - 4. * t + 1.) * _slope)
		/ float64(_duration);
}

void SmoothScroll::step(crl::time now) {
	if (!_active) {
		return;
	}
	if (_tracking && std::abs(_position() - _applied) > kExternalShiftThreshold) {
		cancel();
		return;
	}
	const auto t = (_duration > 0)
		? std::clamp((now - _started) / float64(_duration), 0., 1.)
		: 1.;
	if (t >= 1.) {
		_move(_target);
		cancel();
		return;
	}
	const auto t2 = t * t;
	const auto t3 = t2 * t;
	const auto pos = _from
		+ (3. * t2 - 2. * t3) * (_target - _from)
		+ (t3 - 2. * t2 + t) * _slope;
	_move(int(std::lround(pos)));
	_applied = _position();
	_tracking = true;
}

bool SmoothScroll::wheelEvent(
		not_null<QWheelEvent*> e,
		int delta,
		int minimum,
		int maximum) {
	if (!OptionSmoothWheelScroll.value()
		|| !DiscreteWheel(e)
		|| !delta
		|| minimum >= maximum) {
		cancel();
		return false;
	}
	const auto now = crl::now();
	const auto wasActive = _active;
	const auto base = wasActive ? _target : _position();
	if ((delta < 0 && base <= minimum) || (delta > 0 && base >= maximum)) {
		if (wasActive) {
			_move(base);
		}
		cancel();
		return false;
	}
	const auto target = std::clamp(base + delta, minimum, maximum);
	const auto currentVelocity = (wasActive && _duration > 0)
		? velocityAt(std::clamp((now - _started) / float64(_duration), 0., 1.))
		: 0.;
	const auto interval = (_lastEventTime > 0)
		? std::max<crl::time>(now - _lastEventTime, 1)
		: kMaxDuration;
	_lastEventTime = now;
	_from = _position();
	_target = target;
	_duration = std::clamp(
		crl::time(std::llround(interval * kDurationToIntervalRatio)),
		kMinDuration,
		kMaxDuration);
	const auto diff = float64(_target - _from);
	const auto carried = currentVelocity * float64(_duration);
	_slope = (diff > 0.)
		? std::clamp(std::max(carried, kDefaultSlope * diff), 0., kMaxSlope * diff)
		: (diff < 0.)
		? std::clamp(std::min(carried, kDefaultSlope * diff), kMaxSlope * diff, 0.)
		: 0.;
	_started = wasActive ? now : (now - kInitialStepOffset);
	_active = true;
	_tracking = false;
	if (!wasActive) {
		const auto weak = QPointer<QObject>(this);
		step(now);
		if (!weak) {
			return true;
		}
		if (_target != _applied) {
			startScheduling();
		} else {
			cancel();
		}
	} else {
		startScheduling();
	}
	return true;
}

void SmoothScroll::cancel() {
	_active = false;
	_tracking = false;
	stopScheduling();
}

} // namespace Ui
