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
};
Talk talkIn(const QString &question);

// "DNS nedir", "what is a VLAN": asks what a word means, not how the device is doing.
bool asksMeaning(const QString &question);

// In the terminal: a question on how something is done, and not on the last command.
bool asksHow(const QString &question, int lastExitCode);

// Whether the question has this name in it as words of its own.
bool mentions(const QString &question, const QString &name);

} // namespace assistant
