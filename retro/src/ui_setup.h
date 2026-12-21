#pragma once

class AppController;
class QQmlApplicationEngine;
class QQuickWindow;

// Grafik ayarları: QGuiApplication'dan ÖNCE çağrılır. Sahne grafiği ve
// çekirdekler aynı OpenGL ES 3 bağlamını paylaşır.
void setupGraphics();

// Loads Main.qml with the "app" context property and the window key filter,
// exactly the way the application wires it up in library mode.
// Returns the root window, or nullptr when loading failed.
QQuickWindow *setupUi(QQmlApplicationEngine &engine, AppController &controller);
