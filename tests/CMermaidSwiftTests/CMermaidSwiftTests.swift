import CMermaid
import XCTest

final class CMermaidSwiftTests: XCTestCase {
    private func layout(_ source: String) -> OpaquePointer? {
        var copy = source
        return copy.withUTF8 { buf in
            let ptr = buf.baseAddress.map { UnsafeRawPointer($0).assumingMemoryBound(to: CChar.self) }
            return mm_layout(ptr, Int32(buf.count), nil)
        }
    }

    func testBasicFlowchartAndDrawList() throws {
        let dl = try XCTUnwrap(layout("flowchart TD\nA[Start] -->|go| B{Check} --> C((Done))\n"))
        defer { mm_drawlist_free(dl) }
        XCTAssertEqual(mm_drawlist_status(dl), Int32(MM_STATUS_OK.rawValue))
        XCTAssertEqual(mm_drawlist_node_count(dl), 3)
        XCTAssertEqual(mm_drawlist_edge_count(dl), 2)
        XCTAssertGreaterThan(mm_drawlist_command_count(dl), 0)
        let bounds = mm_drawlist_bounds(dl)
        XCTAssertEqual(bounds.x, 0)
        XCTAssertEqual(bounds.y, 0)
        XCTAssertGreaterThan(bounds.w, 0)
        XCTAssertGreaterThan(bounds.h, 0)
    }

    func testUnsupportedDiagramReportsKind() throws {
        let dl = try XCTUnwrap(layout("sequenceDiagram\nA->>B: hi\n"))
        defer { mm_drawlist_free(dl) }
        XCTAssertEqual(mm_drawlist_status(dl), Int32(MM_STATUS_UNSUPPORTED_DIAGRAM.rawValue))
        XCTAssertEqual(String(cString: mm_drawlist_unsupported_kind(dl)), "sequenceDiagram")
    }

    func testParseErrorAndNullSafety() throws {
        let dl = try XCTUnwrap(layout("not mermaid"))
        defer { mm_drawlist_free(dl) }
        XCTAssertEqual(mm_drawlist_status(dl), Int32(MM_STATUS_PARSE_ERROR.rawValue))
        XCTAssertFalse(String(cString: mm_drawlist_error(dl)).isEmpty)
        XCTAssertEqual(mm_drawlist_status(nil), Int32(MM_STATUS_PARSE_ERROR.rawValue))
        mm_drawlist_free(nil)
    }

    func testCustomMeasureCallback() throws {
        final class Counter { var count: Int32 = 0 }
        let counter = Counter()
        var opts = MMOptions(
            measure: { ctx, _, _, _, _, outW, outH in
                guard let ctx else { return 0 }
                let c = Unmanaged<Counter>.fromOpaque(ctx).takeUnretainedValue()
                c.count += 1
                outW?.pointee = 80
                outH?.pointee = 24
                return 1
            },
            measure_ctx: Unmanaged.passUnretained(counter).toOpaque(),
            font_size: 14,
            edge_label_font_size: 12,
            node_padding_x: 12,
            node_padding_y: 8,
            rank_gap: 44,
            node_gap: 28,
            max_label_width: 200,
            padding: 8
        )
        let src = "flowchart LR\nA[One] --> B[Two]\n"
        var copy = src
        let dl = try XCTUnwrap(withExtendedLifetime(counter) {
            copy.withUTF8 { buf in
                let ptr = buf.baseAddress.map { UnsafeRawPointer($0).assumingMemoryBound(to: CChar.self) }
                return mm_layout(ptr, Int32(buf.count), &opts)
            }
        })
        defer { mm_drawlist_free(dl) }
        XCTAssertEqual(mm_drawlist_status(dl), Int32(MM_STATUS_OK.rawValue))
        XCTAssertGreaterThanOrEqual(counter.count, 2)
    }
}
