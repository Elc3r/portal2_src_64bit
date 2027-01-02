#pragma once

#include "filesystem.h"
#include "tier1/keyvalues.h"
#include "tier1/utlbuffer.h"
#include <string>

namespace peti
{
inline bool ReplaceFileInMod( IFileSystem *fs, const std::string &temp, const std::string &dest )
{
#ifdef _WIN32
	// The Windows CRT rename used by IFileSystem cannot replace a file.
	if ( fs->FileExists(dest.c_str(),"MOD") )
	{
		std::string backup = dest+".bak";
		if ( !fs->RenameFile(dest.c_str(),backup.c_str(),"MOD") ) return false;
		if ( fs->RenameFile(temp.c_str(),dest.c_str(),"MOD") )
		{
			fs->RemoveFile(backup.c_str(),"MOD");
			return true;
		}
		if ( !fs->RenameFile(backup.c_str(),dest.c_str(),"MOD") )
			Warning("[PuzzleMaker] Previous file retained at %s\n",backup.c_str());
		return false;
	}
#endif
	return fs->RenameFile(temp.c_str(),dest.c_str(),"MOD");
}

inline bool ReadPuzzleText( IFileSystem *files, const std::string &path, std::string &text )
{
	CUtlBuffer buffer(0,0,CUtlBuffer::TEXT_BUFFER);
	if ( !files->ReadFile(path.c_str(),"MOD",buffer) || !buffer.IsValid() || !buffer.TellPut() )
		return false;
	text.assign(static_cast<const char *>(buffer.Base()),buffer.TellPut());
	return true;
}

inline bool StorePuzzle( IFileSystem *files, const std::string &path, KeyValues *data, std::string *committed = nullptr )
{
	if ( path.size()+5 >= MAX_PATH ) return false;
	char dir[MAX_PATH];
	V_ExtractFilePath(path.c_str(),dir,sizeof(dir));
	files->CreateDirHierarchy(dir,"MOD");
	std::string temp = path+".tmp";
	CUtlBuffer text(0,0,CUtlBuffer::TEXT_BUFFER);
	data->RecursiveSaveToFile(text,0);
	// CBaseFileSystem::WriteFile reports success even for a short write.
	// Verify the closed file before replacing a usable chamber or recovery copy.
	std::string staged;
	if ( !text.IsValid() || !files->WriteFile(temp.c_str(),"MOD",text) ||
	     !ReadPuzzleText(files,temp,staged) || staged.size() != size_t(text.TellPut()) ||
	     memcmp(staged.data(),text.Base(),staged.size()) || !ReplaceFileInMod(files,temp,path) )
	{
		files->RemoveFile(temp.c_str(),"MOD");
		return false;
	}
	if ( committed ) committed->swap(staged);
	return true;
}

// One recovery slot per user. Do not remove or overwrite another chamber's
// autosave, including one replaced by an external sync while editing.
struct AutosaveRecord
{
	std::string path, text;

	bool Matches( IFileSystem *files ) const
	{
		std::string current;
		return !path.empty() && ReadPuzzleText(files,path,current) && current == text;
	}

	bool CanWrite( IFileSystem *files, const std::string &dest ) const
	{
		return !files->FileExists(dest.c_str(),"MOD") || (path == dest && Matches(files));
	}

	bool Retire( IFileSystem *files )
	{
		const bool owned = Matches(files);
		if ( owned )
		{
			files->RemoveFile(path.c_str(),"MOD");
			const std::string thumbnail = path.substr(0,path.size()-4)+".jpg";
			if ( !files->FileExists(path.c_str(),"MOD") && files->FileExists(thumbnail.c_str(),"MOD") )
				files->RemoveFile(thumbnail.c_str(),"MOD");
		}
		path.clear();
		text.clear();
		return owned;
	}
};
}
