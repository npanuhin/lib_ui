// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

#include "ui/effects/animations.h"

#include <QtCore/QObject>
#include <QtCore/QPointer>

class QWheelEvent;
class QWidget;
class QWindow;

namespace Ui {

extern const char kOptionSmoothWheelScroll[];

class SmoothScroll final : private QObject {
public:
	SmoothScroll(
		not_null<QWidget*> widget,
		Fn<int()> position,
		Fn<void(int)> move);
	~SmoothScroll();

	[[nodiscard]] bool wheelEvent(
		not_null<QWheelEvent*> e,
		int delta,
		int minimum,
		int maximum);

	void cancel();

private:
	bool eventFilter(QObject *watched, QEvent *e) override;

	void startScheduling();
	void stopScheduling();
	void step(crl::time now);
	[[nodiscard]] float64 velocityAt(float64 t) const;

	const not_null<QWidget*> _widget;
	const Fn<int()> _position;
	const Fn<void(int)> _move;

	Animations::Basic _animation;
	QPointer<QWindow> _window;
	crl::time _started = 0;
	crl::time _duration = 0;
	crl::time _lastEventTime = 0;
	float64 _slope = 0.;
	int _from = 0;
	int _target = 0;
	int _applied = 0;
	bool _active = false;
	bool _tracking = false;

};

} // namespace Ui
