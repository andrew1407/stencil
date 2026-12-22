namespace Stencil.TelegramBot.Domain.Editing;

// One CLI tilt: degrees clockwise about (X, Y) in pixels of the picture after crop/flip/rotate,
// the centre when they are null.
public sealed record TiltSpec(double Degrees, double? X = null, double? Y = null);

// What one tilt did: the degrees applied once the edge stopped it, about pivot (Px, Py) of the view.
public sealed record TiltOutcome(double Applied, double Px, double Py);
