// Everyday words that say at once what the user wants, in Turkish and English. They answer
// without the model, which needs seconds and is not always installed.
#pragma once

#include <QString>

namespace assistant {

// The id of the screen for "my headphones do not connect"; empty if no word is known.
QString screenFor(const QString &question);

// English words to search the packages with for "çizim programı"; empty if no word is known.
QString searchWordsFor(const QString &question);

// Something that is not a question about the device.
enum class Talk {
    None,
    Greeting,
    Thanks,
    Who,        // "who are you", "what can you do"
    Current,    // the weather, the news: nothing a program without the internet can know
};
Talk talkIn(const QString &question);

// "DNS nedir", "what is a VLAN": asks what a word means, not how the device is doing.
bool asksMeaning(const QString &question);

// In the terminal: a question on how something is done, and not on the last command.
bool asksHow(const QString &question, int lastExitCode);

// "which mountain is the highest" wants an answer, "see how warm it is" wants a screen.
bool isQuestion(const QString &text);

// Whether it can be about the device or about what is on the screen. The small model does not
// notice by itself that it was asked something else.
bool aboutDevice(const QString &question);
// "find large files", "büyük dosyaları bul": something to do, not a question about the screen.
bool asksToDo(const QString &question);

// "tr" or "en" for a question that is clearly in one of them, otherwise the given language: an
// answer comes in the language of the question, whatever the interface speaks.
QString languageOf(const QString &question, const QString &otherwise);

// Whether the question has this name in it as words of its own.
bool mentions(const QString &question, const QString &name);

} // namespace assistant
