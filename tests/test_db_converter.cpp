#include <iostream>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <memory>
#include <vector>
#include <filesystem>

#include "db/DbConverter.h"
#include "db/DbManagerSQLite.h"
#include "db/DbManagerJson.h"
#include <sqlite3.h>

static void removeIfExists(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(path, ec);
}

static std::string getTempFilePath(const std::string& filename) {
    std::error_code ec;
    auto tempDir = std::filesystem::temp_directory_path(ec);
    if (ec) {
        return filename;
    }
    return (tempDir / filename).string();
}

static const NodeData* findNode(const std::vector<NodeData>& list, NodeId id) {
    for (const auto& n : list) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

int main()
{
    std::cout << "========================================\n";
    std::cout << " STARTING DB CONVERTER TESTS\n";
    std::cout << "========================================\n";

    // 1. Format Detection Tests
    std::cout << "[TEST] 1. Verifying format detection...\n";
    {
        assert(DbConverter::detectFormat("test.json") == DbConverter::Format::Json);
        assert(DbConverter::detectFormat("test.db") == DbConverter::Format::SQLite);
        assert(DbConverter::detectFormat("test.sqlite") == DbConverter::Format::SQLite);
        assert(DbConverter::detectFormat("test.sqlite3") == DbConverter::Format::SQLite);
        assert(DbConverter::detectFormat("unknown.txt") == DbConverter::Format::Unknown);
        std::cout << " -> PASSED: Extension detection works.\n";
    }

    // 2. Conversion JSON -> SQLite -> JSON Roundtrip
    std::cout << "[TEST] 2. Verifying JSON -> SQLite -> JSON roundtrip...\n";
    std::string sampleJson = getTempFilePath("test_sample_input.json");
    removeIfExists(sampleJson);
    {
        std::ofstream ofs(sampleJson);
        assert(ofs.good());
        ofs << R"({
  "layers": [
    {"id": 1, "name": "Frontend", "kind": "Presentation", "attributes": "{}", "checksum": 100, "status": "approved", "reviewer": "Alice"},
    {"id": 2, "name": "Gateway",  "kind": "Network",      "attributes": "{}", "checksum": 101, "status": "approved", "reviewer": "Bob"},
    {"id": 3, "name": "Backend",  "kind": "Services",     "attributes": "{}", "checksum": 102, "status": "approved", "reviewer": "Charlie"},
    {"id": 4, "name": "Database", "kind": "Persistence",  "attributes": "{}", "checksum": 103, "status": "approved", "reviewer": "Diana"}
  ],
  "nodes": [
    {"id": 1,  "name": "WebApp",      "type": "WebClient", "parent_id": null, "metadata": {"x": 50,  "y": 50},  "attributes": "{}", "checksum": 1,  "status": "approved", "reviewer": "A", "layers": [1]},
    {"id": 2,  "name": "MobileApp",   "type": "Mobile",    "parent_id": null, "metadata": {"x": 50,  "y": 150}, "attributes": "{}", "checksum": 2,  "status": "approved", "reviewer": "A", "layers": [1]},
    {"id": 3,  "name": "APIGateway",  "type": "Gateway",   "parent_id": null, "metadata": {"x": 250, "y": 100}, "attributes": "{}", "checksum": 3,  "status": "approved", "reviewer": "B", "layers": [2]},
    {"id": 4,  "name": "AuthService", "type": "Service",   "parent_id": null, "metadata": {"x": 450, "y": 50},  "attributes": "{}", "checksum": 4,  "status": "approved", "reviewer": "C", "layers": [3]},
    {"id": 5,  "name": "OrderSvc",    "type": "Service",   "parent_id": null, "metadata": {"x": 450, "y": 150}, "attributes": "{}", "checksum": 5,  "status": "approved", "reviewer": "C", "layers": [3]},
    {"id": 6,  "name": "BillingSvc",  "type": "Service",   "parent_id": null, "metadata": {"x": 450, "y": 250}, "attributes": "{}", "checksum": 6,  "status": "approved", "reviewer": "C", "layers": [3]},
    {"id": 7,  "name": "WorkerPod",   "type": "Service",   "parent_id": 8,    "metadata": {"x": 20,  "y": 40},  "attributes": "{}", "checksum": 7,  "status": "approved", "reviewer": "C", "layers": [3]},
    {"id": 8,  "name": "Cluster",     "type": "container", "parent_id": null, "metadata": {"x": 650, "y": 100}, "attributes": "{}", "checksum": 8,  "status": "approved", "reviewer": "C", "layers": [3]},
    {"id": 9,  "name": "PrimaryDB",   "type": "Database",  "parent_id": null, "metadata": {"x": 850, "y": 100}, "attributes": "{}", "checksum": 9,  "status": "approved", "reviewer": "D", "layers": [4]},
    {"id": 10, "name": "CacheRedis",  "type": "Cache",     "parent_id": null, "metadata": {"x": 850, "y": 220}, "attributes": "{}", "checksum": 10, "status": "approved", "reviewer": "D", "layers": [4]}
  ],
  "edges": [
    {"id": 1, "src_node_id": 1, "src_layer_id": 1, "dst_node_id": 3, "dst_layer_id": 2, "name": "HTTPS",   "edge_type": "https", "attributes": "{}", "checksum": 11, "status": "approved", "reviewer": "A"},
    {"id": 2, "src_node_id": 2, "src_layer_id": 1, "dst_node_id": 3, "dst_layer_id": 2, "name": "Mobile",  "edge_type": "https", "attributes": "{}", "checksum": 12, "status": "approved", "reviewer": "A"},
    {"id": 3, "src_node_id": 3, "src_layer_id": 2, "dst_node_id": 4, "dst_layer_id": 3, "name": "Auth",    "edge_type": "grpc",  "attributes": "{}", "checksum": 13, "status": "approved", "reviewer": "B"},
    {"id": 4, "src_node_id": 3, "src_layer_id": 2, "dst_node_id": 5, "dst_layer_id": 3, "name": "Orders",  "edge_type": "grpc",  "attributes": "{}", "checksum": 14, "status": "approved", "reviewer": "B"},
    {"id": 5, "src_node_id": 5, "src_layer_id": 3, "dst_node_id": 6, "dst_layer_id": 3, "name": "Bill",    "edge_type": "grpc",  "attributes": "{}", "checksum": 15, "status": "approved", "reviewer": "C"},
    {"id": 6, "src_node_id": 5, "src_layer_id": 3, "dst_node_id": 9, "dst_layer_id": 4, "name": "Persist", "edge_type": "sql",   "attributes": "{}", "checksum": 16, "status": "approved", "reviewer": "C"},
    {"id": 7, "src_node_id": 7, "src_layer_id": 3, "dst_node_id": 10,"dst_layer_id": 4, "name": "Cache",   "edge_type": "tcp",   "attributes": "{}", "checksum": 17, "status": "approved", "reviewer": "C"}
  ],
  "layout": {
    "nodes": {
      "1":  {"x": 50.0,  "y": 50.0},
      "2":  {"x": 50.0,  "y": 150.0},
      "3":  {"x": 250.0, "y": 100.0},
      "4":  {"x": 450.0, "y": 50.0},
      "5":  {"x": 450.0, "y": 150.0},
      "6":  {"x": 450.0, "y": 250.0},
      "7":  {"x": 20.0,  "y": 40.0},
      "8":  {"x": 650.0, "y": 100.0},
      "9":  {"x": 850.0, "y": 100.0},
      "10": {"x": 850.0, "y": 220.0}
    }
  }
})";
    }

    std::string tempDb = getTempFilePath("test_roundtrip.db");
    std::string tempJson = getTempFilePath("test_roundtrip.json");

    removeIfExists(tempDb);
    removeIfExists(tempJson);

    // JSON -> SQLite
    Result r1 = DbConverter::jsonToSqlite(sampleJson, tempDb, true);
    assert(r1.ok);
    std::cout << " -> PASSED: jsonToSqlite succeeded: " << r1.message << "\n";

    // Verify SQLite contents via DbManagerSQLite
    {
        DbManagerSQLite sqliteDb;
        Result rOpen = sqliteDb.open(tempDb);
        assert(rOpen.ok);

        auto nodes = sqliteDb.getAllNodes();
        auto layers = sqliteDb.getAllLayers();
        auto edges = sqliteDb.getAllEdges();

        assert(nodes.size() == 10);
        assert(layers.size() == 4);
        assert(edges.size() == 7);

        // Check node 7 and 8 parent relationship
        const NodeData* n7 = findNode(nodes, 7);
        assert(n7 != nullptr);
        assert(n7->parentId.has_value());
        assert(*n7->parentId == 8);

        // Check node 8 has no parent
        const NodeData* n8 = findNode(nodes, 8);
        assert(n8 != nullptr);
        assert(!n8->parentId.has_value());

        // Check layout coordinates preserved in metadata
        assert(!n7->metadata.empty());
        assert(n7->metadata.find("\"x\"") != std::string::npos);

        sqliteDb.close();
    }
    std::cout << " -> PASSED: SQLite database validated.\n";

    // SQLite -> JSON
    Result r2 = DbConverter::sqliteToJson(tempDb, tempJson, true);
    assert(r2.ok);
    std::cout << " -> PASSED: sqliteToJson succeeded: " << r2.message << "\n";

    // Verify JSON contents via DbManagerJson
    {
        DbManagerJson jsonDb;
        Result rOpen = jsonDb.open(tempJson);
        assert(rOpen.ok);

        auto nodes = jsonDb.getAllNodes();
        auto layers = jsonDb.getAllLayers();
        auto edges = jsonDb.getAllEdges();

        assert(nodes.size() == 10);
        assert(layers.size() == 4);
        assert(edges.size() == 7);

        const NodeData* n7 = findNode(nodes, 7);
        assert(n7 != nullptr);
        assert(n7->parentId.has_value());
        assert(*n7->parentId == 8);

        // Check layout coordinates
        assert(!n7->metadata.empty());
        assert(n7->metadata.find("\"x\"") != std::string::npos);

        jsonDb.close();
    }
    std::cout << " -> PASSED: Roundtrip JSON validated.\n";

    // 3. Test generic convert API with auto-detection
    std::cout << "[TEST] 3. Verifying generic convert API with auto-detection...\n";
    std::string autoDb = getTempFilePath("test_auto.db");
    removeIfExists(autoDb);

    Result rAuto = DbConverter::convert(tempJson, autoDb, true);
    assert(rAuto.ok);

    std::string autoJson = getTempFilePath("test_auto.json");
    removeIfExists(autoJson);

    Result rAutoRev = DbConverter::convert(autoDb, autoJson, true);
    assert(rAutoRev.ok);
    std::cout << " -> PASSED: Auto-detection convert bidirectional succeeded.\n";

    // 4. Test error handling (missing file, same source and target, invalid format)
    std::cout << "[TEST] 4. Verifying error handling...\n";
    Result rErr1 = DbConverter::convert(getTempFilePath("definitely_does_not_exist_12345.json"), getTempFilePath("out.db"), true);
    assert(!rErr1.ok);

    Result rErr2 = DbConverter::convert(tempJson, tempJson, true);
    assert(!rErr2.ok);

    std::string dummyTxt = getTempFilePath("dummy.txt");
    {
        std::ofstream ofs(dummyTxt);
        ofs << "not a db or json";
    }
    Result rErr3 = DbConverter::convert(dummyTxt, getTempFilePath("out.db"), true);
    assert(!rErr3.ok);
    std::cout << " -> PASSED: Error handling handled invalid inputs correctly.\n";

    // 5. Test Edge Name Migration & Bidirectional Persistence
    std::cout << "[TEST] 5. Verifying Edge Name migration and conversion...\n";
    std::string legacyDbPath = getTempFilePath("legacy_no_name.db");
    removeIfExists(legacyDbPath);
    {
        // Create a raw SQLite DB with edges table WITHOUT the name column
        sqlite3* rawDb = nullptr;
        assert(sqlite3_open(legacyDbPath.c_str(), &rawDb) == SQLITE_OK);
        const char* legacySchema = 
            "CREATE TABLE nodes (id INTEGER PRIMARY KEY, name TEXT, type TEXT, parent_id INTEGER, metadata TEXT, attributes TEXT, checksum INTEGER, status TEXT, reviewer TEXT);"
            "CREATE TABLE layers (id INTEGER PRIMARY KEY, name TEXT, kind TEXT, metadata TEXT, attributes TEXT, checksum INTEGER, status TEXT, reviewer TEXT);"
            "CREATE TABLE node_layers (node_id INTEGER, layer_id INTEGER, PRIMARY KEY (node_id, layer_id));"
            "CREATE TABLE edges (id INTEGER PRIMARY KEY, src_node_id INTEGER, src_layer_id INTEGER, dst_node_id INTEGER, dst_layer_id INTEGER, edge_type TEXT, metadata TEXT, attributes TEXT, checksum INTEGER, status TEXT, reviewer TEXT);"
            "INSERT INTO nodes(id, name, type) VALUES(1, 'NodeA', 'service'), (2, 'NodeB', 'service');"
            "INSERT INTO layers(id, name, kind) VALUES(1, 'Default', 'logical');"
            "INSERT INTO node_layers(node_id, layer_id) VALUES(1, 1), (2, 1);"
            "INSERT INTO edges(id, src_node_id, src_layer_id, dst_node_id, dst_layer_id, edge_type, attributes, checksum, status) VALUES(1, 1, 1, 2, 1, 'legacy_type', '{}', 999, 'new');";
        char* err = nullptr;
        assert(sqlite3_exec(rawDb, legacySchema, nullptr, nullptr, &err) == SQLITE_OK);
        sqlite3_close(rawDb);

        // Open via DbManagerSQLite (which executes the auto-migration ALTER TABLE edges ADD COLUMN name)
        DbManagerSQLite mgr;
        Result rOpen = mgr.open(legacyDbPath);
        assert(rOpen.ok);

        auto edges = mgr.getAllEdges();
        assert(edges.size() == 1);
        assert(edges[0].name.empty());
        assert(edges[0].edgeType == "legacy_type");

        // Now create a new edge with an explicit name
        EdgeData newEdge;
        newEdge.srcNode = 1;
        newEdge.srcLayer = 1;
        newEdge.dstNode = 2;
        newEdge.dstLayer = 1;
        newEdge.name = "SecureChannel";
        newEdge.edgeType = "tls";
        newEdge.status = Status::Approved;
        EdgeId newEdgeId = 0;
        assert(mgr.createEdge(newEdge, newEdgeId).ok);

        auto updatedEdges = mgr.getAllEdges();
        assert(updatedEdges.size() == 2);
        assert(updatedEdges[1].name == "SecureChannel");
        assert(updatedEdges[1].edgeType == "tls");
        mgr.close();

        // Convert SQLite -> JSON
        std::string migratedJsonPath = getTempFilePath("migrated_edges.json");
        removeIfExists(migratedJsonPath);
        Result rConv = DbConverter::sqliteToJson(legacyDbPath, migratedJsonPath, true);
        assert(rConv.ok);

        // Verify JSON contains both edges with proper name
        DbManagerJson jsonDb;
        assert(jsonDb.open(migratedJsonPath).ok);
        auto jsonEdges = jsonDb.getAllEdges();
        assert(jsonEdges.size() == 2);
        assert(jsonEdges[0].name.empty());
        assert(jsonEdges[0].edgeType == "legacy_type");
        assert(jsonEdges[1].name == "SecureChannel");
        assert(jsonEdges[1].edgeType == "tls");
        jsonDb.close();

        // Convert back JSON -> SQLite
        std::string roundtripDbPath = getTempFilePath("roundtrip_edges.db");
        removeIfExists(roundtripDbPath);
        Result rConvBack = DbConverter::jsonToSqlite(migratedJsonPath, roundtripDbPath, true);
        assert(rConvBack.ok);

        DbManagerSQLite roundtripDb;
        assert(roundtripDb.open(roundtripDbPath).ok);
        auto roundtripEdges = roundtripDb.getAllEdges();
        assert(roundtripEdges.size() == 2);
        assert(roundtripEdges[0].name.empty());
        assert(roundtripEdges[0].edgeType == "legacy_type");
        assert(roundtripEdges[1].name == "SecureChannel");
        assert(roundtripEdges[1].edgeType == "tls");
        roundtripDb.close();

        removeIfExists(legacyDbPath);
        removeIfExists(migratedJsonPath);
        removeIfExists(roundtripDbPath);
        std::cout << " -> PASSED: Legacy DB migration, edge name round-trip across SQLite & JSON validated.\n";
    }

    // Cleanup
    removeIfExists(sampleJson);
    removeIfExists(tempDb);
    removeIfExists(tempJson);
    removeIfExists(autoDb);
    removeIfExists(autoJson);
    removeIfExists(dummyTxt);
    removeIfExists(dummyTxt);

    std::cout << "==============================================\n";
    std::cout << " ALL DB CONVERTER TESTS PASSED SUCCESSFULLY!\n";
    std::cout << "==============================================\n";

    return 0;
}
