# Privacy

Desktop Companion runs on your computer. It has no account, no advertising and
no usage tracking. It connects to the internet in two cases only, both off until
you choose them: you turn on an online AI provider in the optional assistant, or
you download speech recognition. **Check for updates** only opens the download
page in your browser.

## What he notices by default

- the time, and when the last keyboard or mouse input happened
- where the mouse pointer is, and whether a mouse button is pressed
- roughly where you are writing: the position of the text cursor or window
- the battery level and whether the charger is connected
- whether the screen is off or locked, and whether an app is full-screen
- where on the screen a Windows notification is showing

He guesses that you are typing because input keeps arriving while the mouse
rests. None of this is saved as a history or sent anywhere.

## What he only notices if you allow it

**Notice what kind of app is in front** is off until you turn it on. He then
uses the file name of the program in front to tell work, video and calls apart,
and forgets the name straight away. Password managers, banking and sign-in
programs are always ignored, and so are the programs on your own list. Browsers
are never put in a category.

## The optional assistant

It is off until you choose who answers in **Assistant settings**. The chat window
always shows who that is.

- **An online AI provider.** When you choose OpenAI (ChatGPT), Google Gemini,
  NVIDIA NIM, DeepSeek, Claude (Anthropic), or a custom OpenAI-compatible HTTPS
  service, each message goes to that provider, together with the conversation so
  far, files you shared in it, what he remembers about you, and the time if he
  looks it up. That provider's privacy policy applies (for example
  [OpenAI](https://openai.com/policies/privacy-policy/),
  [Google](https://policies.google.com/privacy),
  [NVIDIA](https://www.nvidia.com/en-us/about-nvidia/privacy-policy/),
  [DeepSeek](https://cdn.deepseek.com/policies/en-US/deepseek-privacy-policy.html),
  or [Anthropic](https://www.anthropic.com/legal/privacy)). Custom remote
  addresses must use HTTPS. Nothing is sent unless you send a message.
- **A model on this computer.** The same goes to the program you run for it, such
  as Ollama, at an address on this computer. Other addresses are refused.

**Conversations** are not saved. They are gone when you start a new one or quit.

**Files** are shared only when you pick one in the chat.

**The microphone** is on only between your click on **Speak** and your next
click, for at most a minute. Speech becomes text on this computer and waits in
the input field until you send it. The recording is never written to disk or
sent. Speech recognition is a one-time download from huggingface.co, which sees
your internet address like any website.

**What he remembers** is added only after you say yes to each item. You can read
and delete all of it in the assistant settings.

**Opening apps and web pages** has to be turned on separately. He can only open a
few fixed Windows programs and web pages, and asks you every time.

**Ctrl+Alt+Space** opens the chat. Windows tells him about this combination only,
not about other keys.

## What he never does

- see which keys you press
- take screenshots, or read window titles or notification text
- open documents you did not share with him
- use the camera, or the microphone without your click

## What is stored on your computer

- **Your settings and his position**, in the Windows registry under
  `HKEY_CURRENT_USER\Software\JCDWHIZ\DesktopCompanion`.
- **A small diagnostic log**, in `%LOCALAPPDATA%\JCDWHIZ\DesktopCompanion`.
  It records when he starts and stops, what he is doing (such as reading or
  sleeping), what you choose in his menu, and technical warnings. Old entries
  are deleted automatically. It is never sent; you decide whether to share it.
  For the assistant it records that a question was asked and which action was
  allowed or refused, never what was said.
- **One entry for starting with Windows**, only if you turn that on.
- **What he remembers about you** (`memory.json`) and the **speech recognition**
  file, in the same folder as the log, only if you use them.
- **Your API keys**, in the Windows Credential Manager (one entry per provider),
  only if you enter them.

The uninstaller removes the program and the start entry, and asks whether to
delete everything else in this list too.
