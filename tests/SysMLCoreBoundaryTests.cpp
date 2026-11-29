#include "SysMLModel.h"
#include "SysMLPlatform.h"

#include <iostream>

namespace uve::platform
{
	std::wstring NewGuid()
	{
		static unsigned int next{};
		auto const suffix = std::to_wstring(++next);
		return L"00000000-0000-0000-0000-" + std::wstring(12 - suffix.size(), L'0') + suffix;
	}
}

int main()
{
	uve::SysMLModel model;
	model.NewModel();
	if (!model.AddPart() || model.Elements().size() != 3)
	{
		std::cerr << "Core model operations failed with a non-Windows identity provider.\n";
		return 1;
	}
	std::wstring id, error;
	if (!model.AddView(uve::ViewpointKind::StaticStructure, id, error) || model.Views().size() != 1)
	{
		std::cerr << "Core view creation failed without UI viewpoint rules.\n";
		return 1;
	}
	return 0;
}
