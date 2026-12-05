#pragma once

#include <cstdint>
#include <vector>
#include <string_view>
#include <unordered_map>

#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

#include "zarchivecommon.h"

// Forward declaration of ZSTD CCtx
struct ZSTD_CCtx_s;

class ZArchiveWriter
{
	struct PathNode
	{
		PathNode() : isFile(false), nameIndex(0xFFFFFFFF) {};
		PathNode(bool isFile, uint32_t nameIndex) : isFile(isFile), nameIndex(nameIndex) {};

		bool isFile;
		uint32_t nameIndex; // index in m_nodeNames

		std::vector<PathNode*> subnodes;

		// file properties
		uint64_t fileOffset{};
		uint64_t fileSize{};
		// directory properties
		uint32_t nodeStartIndex{};
	};

public:
	typedef void(*CB_NewOutputFile)(const int32_t partIndex, void* ctx);
	typedef void(*CB_WriteOutputData)(const void* data, size_t length, void* ctx);

	ZArchiveWriter(CB_NewOutputFile cbNewOutputFile, CB_WriteOutputData cbWriteOutputData, void* ctx, int compressionLevel = 2, uint32_t numThreads = 0);
	~ZArchiveWriter();

	bool StartNewFile(const char* path); // creates a new virtual file and makes it active
	void AppendData(const void* data, size_t size); // appends data to currently active file
	bool MakeDir(const char* path, bool recursive = false);
	void Finalize();

private:
	PathNode* GetNodeByPath(PathNode* root, std::string_view path);
	PathNode* FindSubnodeByName(PathNode* parent, std::string_view nodeName);

	uint32_t CreateNameEntry(std::string_view name);

	void OutputData(const void* data, size_t length);
	uint64_t GetCurrentOutputOffset() const;

	void QueueBlock(const uint8_t* uncompressedData);
	void FlushPendingBlocks();
	void WorkerThread(uint32_t threadIndex);
	void StoreBlock(const uint8_t* uncompressedData);

	void WriteOffsetRecords();
	void WriteNameTable();
	void WriteFileTree();
	void WriteMetaData();
	void WriteFooter();

private:
	// callbacks
	CB_NewOutputFile m_cbNewOutputFile;
	CB_WriteOutputData m_cbWriteOutputData;
	void* m_cbCtx;
	// file tree
	PathNode m_rootNode;
	PathNode* m_currentFileNode{ nullptr };
	std::vector<std::string> m_nodeNames;
	std::vector<uint32_t> m_nodeNameOffsets;
	std::unordered_map<std::string, uint32_t> m_nodeNameLookup;
	// footer
	_ZARCHIVE::Footer m_footer;
	// writes and compression
	std::vector<uint8_t> m_currentWriteBuffer;
	std::vector<uint8_t> m_compressionBuffer;
	uint64_t m_currentCompressedWriteIndex{ 0 }; // output file write index
	uint64_t m_currentInputOffset{ 0 }; // current offset within uncompressed file data
	// uncompressed-to-compressed offset records
	uint64_t m_numWrittenOffsetRecords{ 0 };
	std::vector<_ZARCHIVE::CompressionOffsetRecord> m_compressionOffsetRecord;
	// hashing
	struct Sha_256* m_mainShaCtx{};
	uint8_t m_integritySha[32];

	// Multithreaded compression
	int m_compressionLevel{ 2 };
	uint32_t m_numThreads{ 1 };

	struct BlockTask
	{
		std::vector<uint8_t> uncompressedData;
		std::vector<uint8_t> compressedData;
		size_t outputSize{ 0 };
	};

	std::vector<BlockTask> m_pendingBlocks;
	static constexpr size_t BATCH_BLOCKS = 64; // 4MB chunks

	struct WorkerContext
	{
		struct ZSTD_CCtx_s* cctx{ nullptr };
	};
	std::vector<WorkerContext> m_workers;
	std::vector<std::thread> m_threadPool;
	std::mutex m_batchMutex;
	std::condition_variable m_cvStart;
	std::condition_variable m_cvDone;
	std::atomic<uint32_t> m_nextBlockIdx{ 0 };
	std::atomic<uint32_t> m_activeWorkers{ 0 };
	bool m_hasBatchWork{ false };
	std::atomic<bool> m_stopWorkers{ false };
};