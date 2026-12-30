// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "CMermaid",
    products: [
        .library(name: "CMermaid", targets: ["CMermaid"])
    ],
    targets: [
        .target(
            name: "CMermaid",
            path: ".",
            exclude: [
                ".github",
                ".gitignore",
                "bench",
                "CMakeLists.txt",
                "CONTRIBUTING.md",
                "LICENSE",
                "NOTICE",
                "README.md",
                "SECURITY.md",
                "tests",
                "TRADEMARKS.md"
            ],
            sources: ["src"],
            publicHeadersPath: "include",
            linkerSettings: [.linkedLibrary("m", .when(platforms: [.linux]))]
        ),
        .testTarget(
            name: "CMermaidSwiftTests",
            dependencies: ["CMermaid"],
            path: "tests/CMermaidSwiftTests"
        )
    ],
    cLanguageStandard: .c99
)
