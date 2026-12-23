using System.Globalization;
using System.Text;
using Stencil.TelegramBot.Domain.Llm;

namespace Stencil.TelegramBot.Bot.Telegram.Messaging;

public static partial class Replies
{
    public static string ChatModeOn() => BotStrings.Reply("chatModeOn");

    public static string ChatModeOff() => BotStrings.Reply("chatModeOff");

    // Chat mode itself is untouched, which the reply spells out when it is on.
    public static string ChatHistoryCleared(bool chatModeOn) =>
        BotStrings.Reply(chatModeOn ? "chatClearedModeOn" : "chatCleared");

    public static string PromptWorking() => BotStrings.Reply("promptWorking");

    public static string ScriptWorking() => BotStrings.Reply("scriptWorking");

    // Asked for and delivered, so a notice, never an error; ops already applied stay (/undo walks
    // them back).
    public static string PromptStopped() => Tag(Tone.NOTICE, BotStrings.Reply("promptStopped"));

    public static string PromptStopping() => Tag(Tone.NOTICE, BotStrings.Reply("promptStopping"));

    public static string ChatApiNoProfiles() => Tag(Tone.NOTICE, BotStrings.Reply("chatApiNoProfiles"));

    public static string ChatApiList(IReadOnlyList<LlmProfile> profiles, LlmProfile? current)
    {
        StringBuilder sb = new();
        sb.Append(BotStrings.Reply("chatApiListHeader"));
        foreach (LlmProfile p in profiles)
        {
            sb.Append(BotStrings.Reply(p.Name == current?.Name ? "chatApiListCurrentPrefix" : "chatApiListOtherPrefix"));
            sb.Append(p.Label).Append(BotStrings.Reply("chatApiListSeparator")).Append(p.Summary());
        }
        sb.Append(BotStrings.Reply("chatApiListNowUsing")).Append(current?.Label ?? BotStrings.Reply("chatApiListDefault"));
        return sb.ToString();
    }

    public static string ChatApiSelected(LlmProfile picked) =>
        Tag(Tone.SUCCESS, BotStrings.Reply("chatApiSelected", picked.Label, picked.Summary()));

    public static string ChatApiUnknown(string wanted, IReadOnlyList<LlmProfile> profiles) => Tag(
        Tone.ERROR, BotStrings.Reply("chatApiUnknown", wanted, string.Join(", ", profiles.Select(p => p.Name))));

    // Sent at the END of the plan's turn — the model can ask, but only the user's Yes button clears
    // anything.
    public static string ClearChatConfirm() => BotStrings.Reply("clearChatConfirm");

    public static string ClearChatCanceled() => BotStrings.Reply("clearChatCanceled");

    public static string ChatUsage() => BotStrings.Reply("chatUsage");

    public static string ChatSaveOn() => BotStrings.Reply("chatSaveOn");

    // §12.2: no retroactive delete.
    public static string ChatSaveOff() => BotStrings.Reply("chatSaveOff");

    public static string ChatSaveStatus(bool on) =>
        BotStrings.Reply(on ? "chatSaveStatusOn" : "chatSaveStatusOff");

    public static string ChatRestored(int count) =>
        BotStrings.Reply(count == 1 ? "chatRestoredOne" : "chatRestoredMany", count);

    public static string ChatSaveFailed() => Tag(Tone.WARNING, BotStrings.Reply("chatSaveFailed"));

    public static string SourcesHelp() => BotStrings.Reply("sourcesHelp");

    public static string DrawHelp() => BotStrings.Reply("drawHelp");

    // Mirrors the CLI console's list.
    public static string FilterVariants() => BotStrings.Reply("filterVariants");

    public static string RotateVariants() => BotStrings.Reply("rotateVariants");

    public static string TiltUsage() => BotStrings.Reply("tiltUsage");

    public static string TiltNone() => BotStrings.Reply("tiltNone");

    // The degrees the edge let the tilt turn, short of the ones asked.
    public static string TiltStopped(double applied) =>
        BotStrings.Reply("tiltStopped", applied.ToString("0.##", CultureInfo.InvariantCulture));

    public static string RotateLineUsage() => BotStrings.Reply("rotateLineUsage");

    public static string RotateLineMissing(int n) => BotStrings.Reply("rotateLineMissing", n.ToString(CultureInfo.InvariantCulture));

    public static string RotateLineStopped(int n, double applied) => BotStrings.Reply(
        "rotateLineStopped", n.ToString(CultureInfo.InvariantCulture), applied.ToString("0.##", CultureInfo.InvariantCulture));

    public static string CropUsage() => BotStrings.Reply("cropUsage");

    public static string ConnectUsage() => BotStrings.Reply("connectUsage");

    public static string UrlUsage() => BotStrings.Reply("urlUsage");

    public static string SourceSiteUsage() => BotStrings.Reply("sourceSiteUsage");

    public static string SourceUploadUsage() => BotStrings.Reply("sourceUploadUsage");

    public static string Scraping(string host) => BotStrings.Reply("scraping", host);

    public static string ScrapedFiles(int count, string host) => BotStrings.Reply("scrapedFiles", count, host);

    public static string OptionUnknown(string option) => BotStrings.Reply("optionUnknown", option);

    public static string OptionNotCount(string key, string value) => BotStrings.Reply("optionNotCount", key, value);

    public static string NoImageAtIndex(int index) => BotStrings.Reply("noImageAtIndex", index);

    public static string PromptUsage() => BotStrings.Reply("promptUsage");

    public static string AskCustomHint(string label) => BotStrings.Reply("askCustomHint", label);

    public static string AskClosed() => BotStrings.Reply("askClosed");

    public static string AskTypeAnswer() => BotStrings.Reply("askTypeAnswer");

    public static string AskPickOne() => BotStrings.Reply("askPickOne");

    public static string NothingRunning() => BotStrings.Reply("nothingRunning");

    public static string RetryStale() => BotStrings.Reply("retryStale");

    public static string RemovalCancelled() => BotStrings.Reply("removalCancelled");

    public static string NameAsk(string current) => BotStrings.Reply("nameAsk", current);

    public static string DescriptionAsk(string? current) => BotStrings.Reply("descriptionAsk", string.IsNullOrEmpty(current) ? BotStrings.Reply("descriptionNone") : BotStrings.Reply("descriptionCurrent", current));

    public static string ThisImage() => BotStrings.Reply("thisImage");

    public static string PictureCaption(int n, int count) => BotStrings.Reply("pictureCaption", n, count);

    public static string PictureGone() => Tag(Tone.NOTICE, BotStrings.Reply("pictureGone"));

    public static string PictureServerGone() => Tag(Tone.NOTICE, BotStrings.Reply("pictureServerGone"));

    public static string PictureOpened(string name) => Tag(Tone.SUCCESS, BotStrings.Reply("pictureOpened", name));

    // A .stencil bundle has no description field, so a local save says it in the caption (llm-chat §14.5).
    public static string PictureSavedLocal(string name, string description = "") =>
        Tag(Tone.SUCCESS, BotStrings.Reply("pictureSavedLocal", name)) + (description.Length > 0 ? "\n" + description : "");

    public static string PictureSavedServer(string name, string url) =>
        Tag(Tone.SUCCESS, BotStrings.Reply("pictureSavedServer", name, Host(url)));

    // llm-chat.md §14.6: why a clip's button has no frame to act on — the CLI's frame grab needs ffmpeg.
    public static string ClipNoFrame(string mediaType) =>
        Tag(Tone.NOTICE, BotStrings.Reply(mediaType == "image/gif" ? "clipNoFrameGif" : "clipNoFrameVideo"));

    public static string PictureSaveFailed(string reason) => Tag(Tone.ERROR, BotStrings.Reply("pictureSaveFailed", reason));
}
