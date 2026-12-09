// Sunstorm "Upland" resource system: SResource, SResourceFactory, SCatalog,
// SCatalogItem and SFileHandler. Reimplemented from the behaviour of the
// original sresource library (catalog lookup, reference counting, the
// type -> class factory and the catalog's serialized format).
#include <string.h>
#include <stdio.h>
#include <afxwin.h>
#include <afxtempl.h>

#include "sresource.h"
#include "SResourceTypes.h"
#include "SResourceFactory.h"
#include "SCatalog.h"
#include "SCatalogItem.h"
#include "SFileHandler.h"
#include "SWindow.h"
#include "SScreen.h"
#include "SDialog.h"
#include "SButton.h"
#include "SMultiImage.h"
#include "STextCtrl.h"
#include "SEditBox.h"
#include "SListBox.h"
#include "SComboBox.h"
#include "SAnimation.h"
#include "SSprite.h"
#include "SFont.h"
#include "STexture.h"
#include "SModel.h"
#include "SMesh.h"
#include "swave.h"
#include "SSoundEmitter.h"
#include "SSMLoader.h"
#include "sdib.h"

// ------------------------------------------------------------------ SResource
IMPLEMENT_SERIAL(SResource, CObject, 1)

SResource::SResource()
{
    m_nType = 0;
    m_pSrcDCRect.SetRect(0, 0, 0, 0);
    m_pAttachments = new SResourceArray;
    m_iSchema = 1;
}

SResource::~SResource()
{
    delete m_pAttachments;
    m_pAttachments = NULL;
}

void SResource::FreeResources() {}
SResource* SResource::Duplicate(SResource* pExisting)
{
    SResource* r = pExisting ? pExisting : new SResource;
    r->m_nType = m_nType;
    r->m_pSrcDCRect = m_pSrcDCRect;
    r->m_iSchema = m_iSchema;
    return r;
}
void SResource::Detach(int) {}
void SResource::Attach(SResource*, int) {}
void SResource::LoadResources(CString&, LPVOID) {}
BOOL SResource::GetSrcSDCRect(CRect* pRect) { *pRect = m_pSrcDCRect; return TRUE; }
BOOL SResource::WriteToSurface(LPVOID) { return TRUE; }
BOOL SResource::GetPaletteEntries(int, int, RGBQUAD*) { return TRUE; }
BOOL SResource::GetPaletteEntries(int, int, LPPALETTEENTRY) { return TRUE; }
int SResource::GetWidth() { return 0; }
int SResource::GetHeight() { return 0; }

void SResource::Serialize(CArchive& ar)
{
    CObject::Serialize(ar);
    if (ar.IsLoading()) ar >> m_iSchema;
    else ar << m_iSchema;
}

// ----------------------------------------------------------- SResourceFactory
IMPLEMENT_DYNAMIC(SResourceFactory, CObject)

SResourceFactory::SResourceFactory() : m_bUseHalfSizedSprites(FALSE) {}
SResourceFactory::~SResourceFactory() {}

SResource* SResourceFactory::CreateResource(int nType)
{
    switch (nType) {
    case SSRSRC_DIB: return new SDIB;
    case SSRSRC_WAVE: return new SWave;
    case SSRSRC_SPRITE: { SSprite* s = new SSprite; s->SetHalfSized(m_bUseHalfSizedSprites); return s; }
    case SSRSRC_MESH: return new SMesh;
    case SSRSRC_TEXTURE: return new STexture;
    case SSRSRC_ANIMATION: return new SAnimation;
    case SSRSRC_BUTTON: return new SButton;
    case SSRSRC_COMBOBOX: return new SComboBox;
    case SSRSRC_DIALOG: return new SDialog;
    case SSRSRC_EDITBOX: return new SEditBox;
    case SSRSRC_LISTBOX: return new SListBox;
    case SSRSRC_SCREEN: return new SScreen;
    case SSRSRC_WINDOW: return new SWindow;
    case SSRSRC_FONT: return new SFont;
    case SSRSRC_TEXT: return new STextCtrl;
    case SSRSRC_MODEL: return new SModel;
    case SSRSRC_SOUNDEMITTER: return new SSoundEmitter;
    case SSRSRC_SSMLOADER: return new SSMLoader;
    case SSRSRC_FILEHANDLER: return new SFileHandler;
    case SSRSRC_MULTIIMAGE: return new SMultiImage;
    default: return NULL;
    }
}

// Creates a leaf resource (bitmap or wave) and loads it from "path\file".
SResource* SResourceFactory::CreateResource(int nType, CString& path, CString& file)
{
    SResource* r = CreateResource(nType);
    if (!r) return NULL;
    CFile f;
    CString full = path.IsEmpty() ? file : path + '\\' + file;
    if (!f.Open(full, CFile::modeRead | CFile::shareDenyNone)) {
        TRACE("SResourceFactory: cannot open %s\n", (LPCTSTR)full);
        AfxThrowFileException(CFileException::fileNotFound, -1, full);
    }
    if (!r->Load(&f)) {
        TRACE("SResourceFactory: cannot load %s\n", (LPCTSTR)full);
    }
    return r;
}

// ----------------------------------------------------------------- SCatalogItem
IMPLEMENT_SERIAL(SCatalogItem, CObject, 3)

SCatalogItem::SCatalogItem()
{
    m_pOwnerCatalog = NULL;
    m_pResource = NULL;
    m_iResourceType = 0;
    m_iResourceId = 0;
    m_iSubResourceType = 0;
    m_iSubResourceId = 0;
    m_iMode = 0;
    m_pAttachmentList = new SCatalogItemList;
    m_iResourceCount = 0;
    m_bUseHalfSizedSprites = FALSE;
}

SCatalogItem::SCatalogItem(int resType, CString classID, CString name, CString pathName,
                           int subResType, CString subName, SCatalogItemList* AttachmentList)
{
    m_pOwnerCatalog = NULL;
    m_pResource = NULL;
    m_iResourceType = resType;
    m_iResourceId = 0;
    m_iSubResourceType = subResType;
    m_iSubResourceId = 0;
    m_sClassId = classID;
    m_sSubName = subName;
    m_iMode = 0;
    SetPathAndName(pathName, name);
    m_pAttachmentList = new SCatalogItemList;
    if (AttachmentList) m_pAttachmentList->AddTail(AttachmentList);
    m_iResourceCount = 0;
    m_bUseHalfSizedSprites = FALSE;
}

SCatalogItem::~SCatalogItem()
{
    delete m_pAttachmentList;  // children are owned by the catalog's flat list
    delete m_pResource;
}

BOOL SCatalogItem::Leaf() { return m_iResourceType == SSRSRC_DIB || m_iResourceType == SSRSRC_WAVE; }
SResource* SCatalogItem::GetResource() { return m_pResource; }
void SCatalogItem::SetResource(SResource* r) { m_pResource = r; }
void SCatalogItem::IncrimentResourceCount() { m_iResourceCount++; }
void SCatalogItem::DecrimentResourceCount() { m_iResourceCount--; }
int SCatalogItem::GetResourceCount() { return m_iResourceCount; }

void SCatalogItem::SetUseHalfSizedSprites(BOOL bVal)
{
    if (m_pResource && m_pResource->IsKindOf(RUNTIME_CLASS(SSprite)))
        ((SSprite*)m_pResource)->SetHalfSized(bVal);
    m_bUseHalfSizedSprites = bVal;
}

void SCatalogItem::Serialize(CArchive& ar)
{
    UINT schema = ar.GetObjectSchema();
    if (ar.IsStoring()) {
        ar << m_iMode << m_iResourceType << m_sClassId << m_sName << m_sPreReleasePath
           << m_sReleasePath << m_iResourceId << m_iSubResourceType << m_sSubName << m_iSubResourceId;
        if (!Leaf()) {
            if (!m_pResource) {
                SResourceFactory f;
                m_pResource = f.CreateResource(m_iResourceType);
            }
            if (m_pResource) m_pResource->Serialize(ar);
        }
    } else {
        ar >> m_iMode >> m_iResourceType >> m_sClassId >> m_sName >> m_sPreReleasePath
           >> m_sReleasePath >> m_iResourceId >> m_iSubResourceType >> m_sSubName >> m_iSubResourceId;
        if (!Leaf() && schema > 2) {
            SResourceFactory f;
            f.UseHalfSizedSprites() = m_bUseHalfSizedSprites;
            m_pResource = f.CreateResource(m_iResourceType);
            if (!m_pResource) AfxThrowArchiveException(CArchiveException::badClass);
            m_pResource->Serialize(ar);
        }
    }
    m_Attachments.Serialize(ar);
    if (ar.IsStoring() || schema > 1)
        m_pAttachmentList->Serialize(ar);
}

CString SCatalogItem::TypeString()
{
    static const char* names[] = {"None", "Bitmap", "Wave", "Sprite", "Mesh", "Texture", "Actor",
        "Surface", "Animation", "Button", "ComboBox", "Dialog", "EditBox", "ListBox", "Screen",
        "ToolTip", "Window", "Font", "Text", "Model", "SoundEmitter", "SSMLoader", "FileHandler",
        "MultiImage"};
    return m_iResourceType < sizeof(names) / sizeof(names[0]) ? names[m_iResourceType] : "Unknown";
}

CString SCatalogItem::ExtString()
{
    switch (m_iResourceType) {
    case SSRSRC_DIB: return "bmp";
    case SSRSRC_WAVE: return "wav";
    default: return "srs";
    }
}

CString SCatalogItem::SubTypeString() { return ""; }

void SCatalogItem::GetPathList(CStringList& list, CString sPath)
{
    int i = sPath.Find('\\');
    while (i >= 0) {
        list.AddTail(sPath.Left(i));
        sPath = sPath.Right(sPath.GetLength() - i - 1);
        i = sPath.Find('\\');
    }
    if (sPath.GetLength()) list.AddTail(sPath);
}

// Path of sFilePath relative to sBasePath (both '\' separated).
CString SCatalogItem::GetOffsetPath(CString& sBasePath, CString& sFilePath)
{
    CStringList base, file;
    GetPathList(base, sBasePath);
    GetPathList(file, sFilePath);
    CString result = sFilePath;
    if (base.GetCount() && file.GetCount() && base.GetHead().CompareNoCase(file.GetHead()) == 0) {
        POSITION pb = base.GetHeadPosition(), pf = file.GetHeadPosition();
        result = "";
        while (pb && pf && base.GetAt(pb).CompareNoCase(file.GetAt(pf)) == 0) { base.GetNext(pb); file.GetNext(pf); }
        while (pb) { result += "..\\"; base.GetNext(pb); }
        while (pf) { result += file.GetNext(pf); if (pf) result += "\\"; }
    }
    if (!result.IsEmpty() && result[0] == '\\') result = result.Mid(1);
    if (!result.IsEmpty() && result[result.GetLength() - 1] == '\\') result = result.Left(result.GetLength() - 1);
    return result;
}

CString SCatalogItem::GetOffsetPath(CString aPath)
{
    if (!m_pOwnerCatalog) return aPath;
    return GetOffsetPath(m_pOwnerCatalog->PreReleasePath(), aPath);
}

void SCatalogItem::SetPathAndName(CString path, CString name, BOOL mode)
{
    CString p = path;
    if (m_pOwnerCatalog) {
        p = mode ? GetOffsetPath(m_pOwnerCatalog->ReleasePath(), path)
                 : GetOffsetPath(m_pOwnerCatalog->PreReleasePath(), path);
    }
    if (mode) m_sReleasePath = p;
    else m_sPreReleasePath = p;
    m_sName = name;
}

CString SCatalogItem::GetPathAndFile(bool absolutePath, bool includeName)
{
    CString path = (m_pOwnerCatalog && m_pOwnerCatalog->Mode()) ? m_sReleasePath : m_sPreReleasePath;
    if (absolutePath && m_pOwnerCatalog) {
        if (path.GetLength() > 1 && path[1] != ':' && !m_pOwnerCatalog->PreReleasePath().IsEmpty())
            path = m_pOwnerCatalog->GetPath(Type()) + "\\" + path;
        else if (path.IsEmpty())
            path = m_pOwnerCatalog->GetPath(Type());
    }
    if (m_sName.IsEmpty()) path = "";
    else if (includeName) path += "\\" + m_sName + "." + ExtString();
    return path;
}

CString SCatalogItem::Path() { return GetPathAndFile(true, false); }

CString SCatalogItem::GetResourcePath()
{
    CString path = m_pOwnerCatalog ? m_pOwnerCatalog->GetPath(Type()) : CString(".");
    if (m_pOwnerCatalog && m_pOwnerCatalog->Mode() && !path.IsEmpty() && !ReleasePath().IsEmpty())
        path += "\\" + ReleasePath();
    return path;
}

CString SCatalogItem::BuildUniqueIdentifier(int resType, CString classID, CString name, int subType, CString subClass)
{
    CString s;
    s.Format("%s-%s-%s-%d-%d", (LPCTSTR)classID, (LPCTSTR)name, (LPCTSTR)subClass, resType, subType);
    return s;
}

CString SCatalogItem::GetUniqueIdentifier()
{
    return BuildUniqueIdentifier(m_iResourceType, m_sClassId, m_sName, m_iSubResourceType, m_sSubName);
}

void SCatalogItem::Attach(CString sResourceFileName) { m_Attachments.AddTail(sResourceFileName); }
void SCatalogItem::Attach(SCatalogItem* pAttachMe) { m_pAttachmentList->AddTail(pAttachMe); }
void SCatalogItem::UnAttach(SCatalogItem* p)
{
    POSITION pos = m_pAttachmentList->Find(p);
    if (pos) m_pAttachmentList->RemoveAt(pos);
}
void SCatalogItem::Unattach(SResource*) {}

// Instantiates the resource (if the catalog did not already) and loads the
// files it refers to. Only the first reference loads.
void SCatalogItem::Create(LPVOID lpVoid)
{
    if (!m_pResource) {
        SResourceFactory f;
        f.UseHalfSizedSprites() = m_bUseHalfSizedSprites;
        m_pResource = f.CreateResource(Type());
        if (m_pResource) {
            CString file = GetPathAndFile(true, true);
            try {
                CFile fp(file, CFile::modeRead | CFile::shareDenyNone);
                CArchive ar(&fp, CArchive::load, 0x1000, NULL);
                m_pResource->Serialize(ar);
            } catch (CFileException* e) {
                TRACE("SCatalogItem::Create: %s\n", (LPCTSTR)file);
                e->Delete();
            }
        }
    }
    if (m_iResourceCount < 2 && m_pResource) {
        CString prefix = GetResourcePath();
        m_pResource->LoadResources(prefix, lpVoid);
    }
}

// --------------------------------------------------------------------- SCatalog
IMPLEMENT_SERIAL(SCatalog, CObject, 1)

SCatalog::SCatalog()
{
    m_bMode = false;
    m_pItemList = new SCatalogItemList;
    m_iVersion = 1;
    m_iClassVersion = 0;
    m_bUseHalfSizedSprites = FALSE;
    for (int i = 0; i < NUM_RESOURCE_TYPES; i++) m_FirstOfType[i] = NULL;
}

static void LoadCatalog(SCatalog* c, CString fName)
{
    CFile f;
    if (!f.Open(fName, CFile::modeRead | CFile::shareDenyNone)) {
        AfxMessageBox("Unable to open the catalog " + fName);
        AfxThrowFileException(CFileException::fileNotFound, -1, fName);
    }
    CArchive ar(&f, CArchive::load, 0x1000, NULL);
    c->Serialize(ar);
}

SCatalog::SCatalog(CString fName)
{
    m_bMode = false;
    m_iVersion = 1;
    m_iClassVersion = 0;
    m_bUseHalfSizedSprites = FALSE;
    m_pItemList = new SCatalogItemList;
    for (int i = 0; i < NUM_RESOURCE_TYPES; i++) m_FirstOfType[i] = NULL;
    LoadCatalog(this, fName);
}

SCatalog::SCatalog(CString fName, BOOL bUseHalfSizedSprites)
{
    m_bMode = false;
    m_iVersion = 1;
    m_iClassVersion = 0;
    m_pItemList = new SCatalogItemList;
    m_bUseHalfSizedSprites = bUseHalfSizedSprites;
    for (int i = 0; i < NUM_RESOURCE_TYPES; i++) m_FirstOfType[i] = NULL;
    LoadCatalog(this, fName);
}

SCatalog::~SCatalog()
{
    // The list may hold an item more than once; delete each item once.
    while (!m_pItemList->IsEmpty()) {
        SCatalogItem* item = m_pItemList->RemoveHead();
        POSITION p;
        while ((p = m_pItemList->Find(item)) != NULL) m_pItemList->RemoveAt(p);
        delete item;
    }
    delete m_pItemList;
}

BOOL SCatalog::AddItem(SCatalogItem* newItem)
{
    newItem->m_pOwnerCatalog = this;
    newItem->SetPathAndName(newItem->PreReleasePath(), newItem->Name());
    m_pItemList->AddTail(newItem);
    return TRUE;
}

SCatalogItem* SCatalog::GetItem(CString identifier)
{
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->GetUniqueIdentifier().CompareNoCase(identifier) == 0) return it;
    }
    return NULL;
}

bool& SCatalog::Mode() { return m_bMode; }
SCatalogItemList* SCatalog::GetItemList() { return m_pItemList; }

CString SCatalog::GetPath(UINT)
{
    if (Mode()) return m_sAlternatePath.IsEmpty() ? ReleasePath() : m_sAlternatePath;
    return PreReleasePath();
}

POSITION SCatalog::FindFirst(UINT type)
{
    if (type < NUM_RESOURCE_TYPES && m_FirstOfType[type]) return m_FirstOfType[type];
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        POSITION cur = p;
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->Type() == type) {
            if (type < NUM_RESOURCE_TYPES) m_FirstOfType[type] = cur;
            return cur;
        }
    }
    return NULL;
}

SResource* SCatalog::CreateResource(SCatalogItem* item, LPVOID lpVoid)
{
    if (!item) return NULL;
    item->Create(lpVoid);
    return item->GetResource();
}

SResource* SCatalog::GetResource(UINT type, CString classID, CString Name, LPVOID lpVoid)
{
    SCatalogItem* found = NULL;
    for (POSITION p = FindFirst(type); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->Type() != type) continue;
        if (classID.CompareNoCase(it->ClassID()) != 0) continue;
        if (it->SubType() != 0) continue;
        if (!Name.IsEmpty() && Name.CompareNoCase(it->Name()) != 0) continue;
        found = it;
        break;
    }
    if (!found) {
        TRACE("SCatalog::GetResource: no %u %s %s\n", type, (LPCTSTR)classID, (LPCTSTR)Name);
        return NULL;
    }
    found->IncrimentResourceCount();
    if (found->GetResourceCount() >= 2 && found->GetResource()) return found->GetResource();
    found->SetUseHalfSizedSprites(m_bUseHalfSizedSprites);
    return CreateResource(found, lpVoid);
}

SResource* SCatalog::GetResourceByID(UINT type, CString sUniqueID, LPVOID lpVoid)
{
    SCatalogItem* found = NULL;
    for (POSITION p = FindFirst(type); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->Type() == type && sUniqueID.CompareNoCase(it->GetUniqueIdentifier()) == 0) { found = it; break; }
    }
    if (found) found->IncrimentResourceCount();
    return CreateResource(found, lpVoid);
}

void SCatalog::FreeResource(SResource* r)
{
    if (!r) return;
    SCatalogItem* found = NULL;
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->GetResource() == r) { found = it; break; }
    }
    if (found) {
        found->DecrimentResourceCount();
        if (found->GetResourceCount() <= 0) {
            if (found->GetResourceCount() < 0) found->IncrimentResourceCount();
            found->GetResource()->FreeResources();
        }
    } else {
        delete r;
    }
}

// Hands a resource over to the caller: the catalog item keeps a fresh, unloaded copy, so the
// caller may delete the one it has (as the 3D parser does with its textures).
void SCatalog::Detach(SResource* res)
{
    if (!res) return;
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->GetResource() != res) continue;
        it->DecrimentResourceCount();
        it->SetResource(res->Duplicate(NULL));
        return;
    }
}

bool SCatalog::GetClassList(CStringArray* array)
{
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        bool have = false;
        for (int i = 0; i < array->GetSize(); i++) if (array->GetAt(i) == it->ClassID()) { have = true; break; }
        if (!have) array->Add(it->ClassID());
    }
    return true;
}

void SCatalog::GetResourceList(UINT type, CStringArray* array)
{
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->Type() == type) array->Add(it->GetUniqueIdentifier());
    }
}

void SCatalog::GetResourceList(UINT type, CString classID, CStringArray* array)
{
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (it->Type() == type && classID.CompareNoCase(it->ClassID()) == 0) array->Add(it->GetUniqueIdentifier());
    }
}

void SCatalog::Serialize(CArchive& ar)
{
    if (ar.IsStoring()) {
        ar << m_iClassVersion << m_iVersion << m_sClassName << m_sName << m_sPreReleasePath << m_sReleasePath;
    } else {
        ar >> m_iClassVersion >> m_iVersion >> m_sClassName >> m_sName >> m_sPreReleasePath >> m_sReleasePath;
    }
    m_pItemList->Serialize(ar);
    for (POSITION p = m_pItemList->GetHeadPosition(); p;) {
        SCatalogItem* it = m_pItemList->GetNext(p);
        if (!it) continue;
        it->m_pOwnerCatalog = this;
        it->SetUseHalfSizedSprites(m_bUseHalfSizedSprites);
    }
}

// ----------------------------------------------------------------- SFileHandler
class SFileFinder : public CObject {
    DECLARE_SERIAL(SFileFinder)
public:
    SFileFinder() : m_iStart(0), m_iLength(-1), m_dwFlags(0) {}
    CString m_sPath;
    CString m_sID;
    int m_iStart;
    int m_iLength;
    DWORD m_dwFlags;
    virtual void Serialize(CArchive& ar)
    {
        CObject::Serialize(ar);
        if (ar.IsStoring()) ar << m_sID << m_sPath << m_iStart << m_iLength << m_dwFlags;
        else ar >> m_sID >> m_sPath >> m_iStart >> m_iLength >> m_dwFlags;
    }
};
IMPLEMENT_SERIAL(SFileFinder, CObject, 1)

class SFileFinderArray : public CTypedPtrArray<CObArray, SFileFinder*> {};

IMPLEMENT_SERIAL(SFileHandler, SResource, 1)

SFileHandler::SFileHandler() : m_pFiles(new SFileFinderArray), m_dwFlags(0) {}
SFileHandler::~SFileHandler()
{
    for (int i = 0; i < m_pFiles->GetSize(); i++) delete m_pFiles->GetAt(i);
    delete m_pFiles;
}

void SFileHandler::Serialize(CArchive& ar)
{
    SResource::Serialize(ar);
    if (ar.IsStoring()) ar << m_dwFlags;
    else ar >> m_dwFlags;
    m_pFiles->Serialize(ar);
}

int SFileHandler::FileCount() { return m_pFiles->GetSize(); }

BOOL SFileHandler::GetFile(int index, CString& fPath)
{
    if (index < 0 || index >= m_pFiles->GetSize()) return FALSE;
    fPath = m_strPathPrefix + "\\" + m_pFiles->GetAt(index)->m_sPath;
    return TRUE;
}

BOOL SFileHandler::GetFile(CString& fileID, CString& fPath)
{
    for (int i = 0; i < m_pFiles->GetSize(); i++) {
        if (m_pFiles->GetAt(i)->m_sID.CompareNoCase(fileID) == 0) {
            fPath = m_strPathPrefix + "\\" + m_pFiles->GetAt(i)->m_sPath;
            return TRUE;
        }
    }
    return FALSE;
}

BOOL SFileHandler::GetFileID(int index, CString& fID)
{
    if (index < 0 || index >= FileCount()) return FALSE;
    fID = m_pFiles->GetAt(index)->m_sID;
    return TRUE;
}

void SFileHandler::LoadResources(CString& prefixPath, LPVOID) { m_strPathPrefix = prefixPath; }

void SFileHandler::AddFile(CString& fName, CString& fID, int startPos, int length)
{
    SFileFinder* f = new SFileFinder;
    f->m_iLength = length;
    f->m_iStart = startPos;
    f->m_sID = fID;
    f->m_sPath = fName;
    m_pFiles->Add(f);
}

void SFileHandler::RemoveFile(int index)
{
    if (index < 0 || index >= FileCount()) return;
    delete m_pFiles->GetAt(index);
    m_pFiles->RemoveAt(index);
}

void SFileHandler::SetFileID(int index, CString& newID) { if (index >= 0 && index < FileCount()) m_pFiles->GetAt(index)->m_sID = newID; }
void SFileHandler::SetFilePath(int index, CString& path) { if (index >= 0 && index < FileCount()) m_pFiles->GetAt(index)->m_sPath = path; }
DWORD SFileHandler::GetFileFlags(int index) { return (index >= 0 && index < FileCount()) ? m_pFiles->GetAt(index)->m_dwFlags : 0; }
void SFileHandler::SetFileFlags(int index, DWORD dw) { if (index >= 0 && index < FileCount()) m_pFiles->GetAt(index)->m_dwFlags = dw; }
int SFileHandler::Apply(SResourceVisitor*) { return 0; }
