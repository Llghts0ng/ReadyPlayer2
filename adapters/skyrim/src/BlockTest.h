#pragma once

// Steve-block feasibility test (temporary test keys). See BlockTest.cpp.
namespace BlockTest
{
	void Install();
	RE::TESObjectSTAT* StoneBlock();  // the generated stone block (sampled Minecraft texture), or null without the importer's plugin
}
