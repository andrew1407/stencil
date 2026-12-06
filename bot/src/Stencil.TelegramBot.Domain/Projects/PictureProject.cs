namespace Stencil.TelegramBot.Domain.Projects;

// A project made from one reply picture's bytes (llm-chat.md §14): its wanted name before the
// destination frees it, its description, the original and its pixel size.
public sealed record PictureProject(string Name, string Description, byte[] Bytes, string Ext, int Width, int Height);
