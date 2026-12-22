#pragma once

class AppController;
class QQmlApplicationEngine;
class QQuickWindow;

// Graphics settings: called BEFORE QGuiApplication. The scene graph and the cores
// share the same OpenGL ES 3 context.
void setupGraphics();

// Loads Main.qml with the "app" context property and the window key filter,
// exactly the way the application wires it up in library mode.
// Returns the root window, or nullptr when loading failed.
QQuickWindow *setupUi(QQmlApplicationEngine &engine, AppController &controller);
