import SwiftUI

/// The FM-1's look: matte black body, dark rubber buttons with blue backlit labels, red PLAY/STOP, white silkscreen.
enum Ink {
    static let room = Color(red: 0.04, green: 0.04, blue: 0.05)
    static let body = Color(red: 0.08, green: 0.08, blue: 0.094)
    static let plate = Color(red: 0.11, green: 0.114, blue: 0.13)
    static let plate2 = Color(red: 0.137, green: 0.141, blue: 0.16)
    static let rubber = Color(red: 0.165, green: 0.17, blue: 0.19)
    static let rubberHi = Color(red: 0.204, green: 0.208, blue: 0.235)
    static let edge = Color(red: 0.043, green: 0.043, blue: 0.05)
    static let silk = Color(red: 0.85, green: 0.86, blue: 0.89)
    static let dim = Color(red: 0.5, green: 0.52, blue: 0.56)
    static let blue = Color(red: 0.48, green: 0.58, blue: 1.0)
    static let red = Color(red: 1.0, green: 0.29, blue: 0.27)

    static func hex(_ s: String?) -> Color {
        guard let s, s.hasPrefix("#"), let v = UInt32(s.dropFirst(), radix: 16) else { return blue }
        return Color(red: Double(v >> 16 & 255) / 255, green: Double(v >> 8 & 255) / 255, blue: Double(v & 255) / 255)
    }
}

extension View {
    /// the silkscreen: wide uppercase letters
    func silk(_ size: CGFloat = 10.5, _ color: Color = Ink.silk) -> some View {
        font(.system(size: size, weight: .semibold).width(.expanded)).tracking(size * 0.14).foregroundStyle(color)
    }

    /// a backlit label
    func backlit(_ color: Color = Ink.blue, _ size: CGFloat = 11) -> some View {
        font(.system(size: size, weight: .bold).width(.expanded)).tracking(size * 0.1)
            .foregroundStyle(color).shadow(color: color.opacity(0.7), radius: 5)
    }

    func plate(_ pad: CGFloat = 14) -> some View {
        padding(pad)
            .background(LinearGradient(colors: [Ink.plate2, Ink.plate], startPoint: .top, endPoint: .bottom),
                        in: RoundedRectangle(cornerRadius: 14))
            .overlay(RoundedRectangle(cornerRadius: 14).stroke(Ink.edge, lineWidth: 1))
    }
}

/// a rubber button with a backlit label
struct Rubber: ButtonStyle {
    var color: Color = Ink.blue
    var size: CGFloat = 11
    var lit = true
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .backlit(lit ? color : Ink.dim, size)
            .shadow(color: .clear, radius: 0)
            .padding(.horizontal, 12).padding(.vertical, 8)
            .background(LinearGradient(colors: [Ink.rubberHi, Ink.rubber], startPoint: .top, endPoint: .bottom),
                        in: RoundedRectangle(cornerRadius: 9))
            .overlay(RoundedRectangle(cornerRadius: 9).stroke(Ink.edge, lineWidth: 1))
            .shadow(color: .black, radius: 0, y: configuration.isPressed ? 1 : 3)
            .offset(y: configuration.isPressed ? 2 : 0)
    }
}

struct LED: View {
    var on: Bool
    var color: Color = Ink.red
    var body: some View {
        Circle().fill(on ? color : Color(white: 0.15)).frame(width: 8, height: 8)
            .shadow(color: on ? color : .clear, radius: 5)
    }
}
