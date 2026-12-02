// Copyright 2026 Jeonghyeon Ha. All Rights Reserved.

#include "AgentGraphImportCommon.h"

#include "AgentEditorAssetUtils.h"
#include "AgentInputStamp.h"
#include "Containers/Map.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "UObject/Class.h"
#include "UObject/Package.h"

namespace AgentGraphImportCommonLocal
{

static constexpr TCHAR BeginObjectClassPrefix[] = TEXT("Begin Object Class=");
static constexpr TCHAR TopLevelEndObject[] = TEXT("\nEnd Object");
static constexpr TCHAR PinMarker[] = TEXT("CustomProperties Pin (");
static constexpr TCHAR PinNameKey[] = TEXT("PinName=\"");
static constexpr TCHAR PinNameTerminator[] = TEXT("\"");
static constexpr TCHAR LinkedToKey[] = TEXT("LinkedTo=(");
static constexpr TCHAR LinkedToTerminator[] = TEXT(")");
static constexpr TCHAR LinkSeparator[] = TEXT(",");
static constexpr TCHAR LinkPartSeparator[] = TEXT(" ");
static constexpr TCHAR LineBreak[] = TEXT("\n");
static constexpr TCHAR MalformedRootLinkFormat[] = TEXT("Root pin '%s' has a LinkedTo entry '%s' that is not a node name followed by a pin id");
static constexpr TCHAR UnmatchedRootPinFormat[] = TEXT("The target root has no pin named '%s'");
static constexpr TCHAR UnresolvedRootLinkFormat[] = TEXT("Root pin '%s' links to pin %s, which is not among the imported nodes");
static constexpr TCHAR EditorOpenFormat[] = TEXT("An asset editor for %s is open");
static constexpr TCHAR SaveFailedFormat[] = TEXT("Saving package %s failed");
static constexpr TCHAR StampToolKind[] = TEXT("GraphImport");
static constexpr int32 StampFormatVersion = 1;

static bool IsErrorKind(EAgentGraphImportDiagnosticKind Kind)
{
	switch (Kind)
	{
	case EAgentGraphImportDiagnosticKind::UnmatchedRootPin:
	case EAgentGraphImportDiagnosticKind::UnmatchedFunctionIO:
	case EAgentGraphImportDiagnosticKind::NoRoot:
	case EAgentGraphImportDiagnosticKind::CompileError:
	case EAgentGraphImportDiagnosticKind::MissingEntries:
	case EAgentGraphImportDiagnosticKind::ReleasedFromRoot:
	case EAgentGraphImportDiagnosticKind::ScriptVariableKept:
		return false;
	default:
		return true;
	}
}

static FString ExtractBetween(const FString& Line, const TCHAR* Key, const TCHAR* Terminator)
{
	const int32 KeyStart = Line.Find(Key, ESearchCase::CaseSensitive);
	if (KeyStart == INDEX_NONE)
	{
		return FString();
	}
	const int32 ValueStart = KeyStart + FCString::Strlen(Key);
	const int32 ValueEnd = Line.Find(Terminator, ESearchCase::CaseSensitive, ESearchDir::FromStart, ValueStart);
	if (ValueEnd == INDEX_NONE)
	{
		return FString();
	}
	return Line.Mid(ValueStart, ValueEnd - ValueStart);
}

static AgentGraphImportCommon::FEndNodePinLinks ParseEndNodePin(const FString& PinLine, FAgentGraphImportResult& Result)
{
	AgentGraphImportCommon::FEndNodePinLinks Pin;
	Pin.PinName = FName(*ExtractBetween(PinLine, PinNameKey, PinNameTerminator));

	TArray<FString> Links;
	ExtractBetween(PinLine, LinkedToKey, LinkedToTerminator).ParseIntoArray(Links, LinkSeparator, true);
	for (const FString& Link : Links)
	{
		const FString TrimmedLink = Link.TrimStartAndEnd();
		FString NodeName;
		FString PinIdText;
		FGuid PinId;
		if (!TrimmedLink.Split(LinkPartSeparator, &NodeName, &PinIdText) || !FGuid::Parse(PinIdText, PinId))
		{
			AgentGraphImportCommon::AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnmatchedRootPin, FString::Printf(MalformedRootLinkFormat, *Pin.PinName.ToString(), *TrimmedLink));
			continue;
		}
		Pin.LinkedPinIds.Add(PinId);
	}
	return Pin;
}

static void ParseEndNodePins(const FString& EndNodeBlock, TArray<AgentGraphImportCommon::FEndNodePinLinks>& OutEndPins, FAgentGraphImportResult& Result)
{
	int32 PinStart = EndNodeBlock.Find(PinMarker, ESearchCase::CaseSensitive);
	while (PinStart != INDEX_NONE)
	{
		int32 LineEnd = EndNodeBlock.Find(LineBreak, ESearchCase::CaseSensitive, ESearchDir::FromStart, PinStart);
		if (LineEnd == INDEX_NONE)
		{
			LineEnd = EndNodeBlock.Len();
		}
		OutEndPins.Add(ParseEndNodePin(EndNodeBlock.Mid(PinStart, LineEnd - PinStart), Result));
		PinStart = EndNodeBlock.Find(PinMarker, ESearchCase::CaseSensitive, ESearchDir::FromStart, LineEnd);
	}
}

}

void AgentGraphImportCommon::AddDiagnostic(FAgentGraphImportResult& Result, EAgentGraphImportDiagnosticKind Kind, const FString& Detail)
{
	FAgentGraphImportDiagnostic& Diagnostic = Result.Diagnostics.AddDefaulted_GetRef();
	Diagnostic.Kind = Kind;
	Diagnostic.Detail = Detail;
}

FAgentGraphImportResult AgentGraphImportCommon::Finish(FAgentGraphImportResult& Result)
{
	Result.bSucceeded = !Result.Diagnostics.ContainsByPredicate([](const FAgentGraphImportDiagnostic& Diagnostic)
	{
		return AgentGraphImportCommonLocal::IsErrorKind(Diagnostic.Kind);
	});
	return MoveTemp(Result);
}

bool AgentGraphImportCommon::ExtractEndNodeBlocks(const FString& Text, const UClass& EndNodeClass, FString& OutNodeText, TArray<FEndNodePinLinks>& OutEndPins, FAgentGraphImportResult& Result)
{
	using namespace AgentGraphImportCommonLocal;

	const FString EndNodeBegin = FString(BeginObjectClassPrefix) + EndNodeClass.GetPathName() + LinkPartSeparator;
	OutNodeText.Reset();
	bool bFoundEndNode = false;
	int32 SearchFrom = 0;
	for (;;)
	{
		const int32 BlockStart = Text.Find(EndNodeBegin, ESearchCase::CaseSensitive, ESearchDir::FromStart, SearchFrom);
		if (BlockStart == INDEX_NONE)
		{
			OutNodeText += Text.Mid(SearchFrom);
			return bFoundEndNode;
		}
		const int32 EndLineStart = Text.Find(TopLevelEndObject, ESearchCase::CaseSensitive, ESearchDir::FromStart, BlockStart);
		const int32 BlockEnd = EndLineStart == INDEX_NONE ? Text.Len() : EndLineStart + FCString::Strlen(TopLevelEndObject);
		OutNodeText += Text.Mid(SearchFrom, BlockStart - SearchFrom);
		ParseEndNodePins(Text.Mid(BlockStart, BlockEnd - BlockStart), OutEndPins, Result);
		bFoundEndNode = true;
		SearchFrom = BlockEnd;
	}
}

void AgentGraphImportCommon::ConnectEndNodePins(const TSet<UEdGraphNode*>& PastedNodes, TConstArrayView<FEndNodePinLinks> EndPins, TFunctionRef<UEdGraphPin*(FName)> FindEndNodeInputPin, FAgentGraphImportResult& Result)
{
	using namespace AgentGraphImportCommonLocal;

	TMap<FGuid, UEdGraphPin*> PastedPins;
	for (const UEdGraphNode* Node : PastedNodes)
	{
		for (UEdGraphPin* Pin : Node->Pins)
		{
			PastedPins.Add(Pin->PinId, Pin);
		}
	}

	for (const FEndNodePinLinks& EndPin : EndPins)
	{
		if (EndPin.LinkedPinIds.IsEmpty())
		{
			continue;
		}

		UEdGraphPin* TargetPin = FindEndNodeInputPin(EndPin.PinName);
		if (!TargetPin)
		{
			AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnmatchedRootPin, FString::Printf(UnmatchedRootPinFormat, *EndPin.PinName.ToString()));
			continue;
		}

		TargetPin->BreakAllPinLinks();
		for (const FGuid& LinkedPinId : EndPin.LinkedPinIds)
		{
			UEdGraphPin* const* SourcePin = PastedPins.Find(LinkedPinId);
			if (!SourcePin)
			{
				AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::UnmatchedRootPin, FString::Printf(UnresolvedRootLinkFormat, *EndPin.PinName.ToString(), *LinkedPinId.ToString()));
				continue;
			}
			TargetPin->MakeLinkTo(*SourcePin);
		}
	}
}

bool AgentGraphImportCommon::RejectIfEditorOpen(UObject& Asset, FAgentGraphImportResult& Result)
{
	if (!AgentEditorAssetUtils::IsAssetEditorOpen(Asset))
	{
		return false;
	}
	AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::EditorOpen, FString::Printf(AgentGraphImportCommonLocal::EditorOpenFormat, *Asset.GetPathName()));
	return true;
}

FString AgentGraphImportCommon::MakeInputStamp(const FString& Text)
{
	return AgentInputStamp::Make(AgentGraphImportCommonLocal::StampToolKind, AgentGraphImportCommonLocal::StampFormatVersion, Text);
}

bool AgentGraphImportCommon::SkipIfUnchanged(const UObject& StampTarget, const FString& Stamp, bool bReplace, bool bForce, FAgentGraphImportResult& Result)
{
	Result.bUnchanged = bReplace && AgentInputStamp::Matches(StampTarget, Stamp);
	return Result.bUnchanged && !bForce;
}

void AgentGraphImportCommon::SaveAndStampIfRequested(UObject& Asset, UObject& StampTarget, const FString& Stamp, bool bReplace, bool bSave, FAgentGraphImportResult& Result)
{
	const bool bStamp = bReplace && bSave && Result.Diagnostics.IsEmpty();
	if (bStamp)
	{
		AgentInputStamp::Write(StampTarget, Stamp);
	}
	else
	{
		AgentInputStamp::Clear(StampTarget);
	}
	if (!bSave)
	{
		return;
	}
	Result.bSaved = AgentEditorAssetUtils::SaveAssetPackage(Asset);
	if (!Result.bSaved)
	{
		AgentInputStamp::Clear(StampTarget);
		AddDiagnostic(Result, EAgentGraphImportDiagnosticKind::SaveFailed, FString::Printf(AgentGraphImportCommonLocal::SaveFailedFormat, *Asset.GetPackage()->GetName()));
	}
}
