#include "ProgressStore.h"
#include "RivText.h"
#include "PadGameMode.h"
#include "RoadGame.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/DateTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "OnlineSubsystem.h"
THIRD_PARTY_INCLUDES_START
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
#include "steam/steam_api.h"
#pragma pop_macro("ARRAY_COUNT")
THIRD_PARTY_INCLUDES_END

namespace
{
using Bytes=RivWay::Archive::Bytes;
using Blob=RivWay::SaveBlob;
using Choice=RivWay::SaveChoice;
// Steam already provides a separate namespace for each account and App ID.
// The game-specific prefix also avoids collisions on a shared test App ID.
constexpr const char* CloudFile="rivway_career_v1.sav";
uint64 CurrentPlayer()
{
    const auto* Provider=IOnlineSubsystem::Get();
    if(!Provider || Provider->GetSubsystemName()!=FName(TEXT("STEAM")) || !SteamUser()) return 0;
    const auto Id=SteamUser()->GetSteamID();
    return Id.IsValid() ? Id.ConvertToUint64() : 0;
}
void Identity(FRivGame& Game,uint64 Account)
{
    if(!Account || !SteamFriends()) return;
    Game.SteamId=LexToString(Account);
    const char* Name=SteamFriends()->GetPersonaName();
    if(!Name || !Name[0]) return;
    Game.Driver=FString(UTF8_TO_TCHAR(Name)).Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(" "));
}
uint64 Token()
{
    const auto Id=FGuid::NewGuid();
    return ((uint64(Id.A)<<32)|Id.B)|1ull;
}
bool CloudEnabled(uint64 Account,FString& Message)
{
    if(!Account || CurrentPlayer()!=Account || !SteamUser()->BLoggedOn() || !SteamRemoteStorage() || !SteamUtils())
    {
        Message=TEXT("Локальна копія   /   Steam поза мережею"); return false;
    }
    auto* Cloud=SteamRemoteStorage();
    if(!Cloud->IsCloudEnabledForAccount() || !Cloud->IsCloudEnabledForApp())
    {
        Message=TEXT("Локальна копія   /   Steam Cloud вимкнено"); return false;
    }
    uint64 Capacity=0,Available=0;
    if(!Cloud->GetQuota(&Capacity,&Available) || !Capacity)
    {
        Message=TEXT("Локальна копія   /   немає квоти Steam Cloud"); return false;
    }
    return true;
}
bool ReadLocal(const FString& File,uint64 Owner,Blob& Out)
{
    const auto Length=IFileManager::Get().FileSize(*File);
    if(Length<=0 || Length>int64(Blob::MaxBytes)) return false;
    TArray<uint8> Buffer;
    return FFileHelper::LoadFileToArray(Buffer,*File) && Out.Decode(Buffer.GetData(),Buffer.Num(),Owner);
}
bool AtomicFile(const FString& File,const Bytes& Data)
{
    auto& Files=IFileManager::Get();
    const FString Tmp=File+TEXT(".tmp");
    if(!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Data.data(),int32(Data.size())),*Tmp)) return false;
    if(Files.FileSize(*Tmp)!=int64(Data.size())) return false;
    return Files.Move(*File,*Tmp,true,false,false,true);
}
// Keep a single lossless Cloud file. The local copy stays independent of the
// compressor. Bound the raw length before allocating for a downloaded file.
constexpr uint32 CloudTag=0x315a5752u;
Bytes PackCloud(const Bytes& Raw)
{
    int64 Size=0;
    if(Raw.empty() || Raw.size()>Blob::MaxBytes ||
       !FCompression::CompressMemoryBound(NAME_Zlib,Size,int64(Raw.size()))) return {};
    Bytes Compressed(size_t(Size)+12,0);
    if(!FCompression::CompressMemory(NAME_Zlib,Compressed.data()+12,Size,Raw.data(),int64(Raw.size()),COMPRESS_BiasSize)) return {};
    const uint32 N=uint32(Raw.size());
    const uint32 Sum=RivWay::Archive::Check(Compressed.data()+12,size_t(Size));
    FMemory::Memcpy(Compressed.data(),&CloudTag,4);
    FMemory::Memcpy(Compressed.data()+4,&N,4);
    FMemory::Memcpy(Compressed.data()+8,&Sum,4);
    Compressed.resize(size_t(Size)+12);
    return Compressed;
}
bool UnpackCloud(const Bytes& Data,uint64 Owner,Blob& Out)
{
    if(Data.size()<=12 || Data.size()>Blob::MaxBytes) return false;
    uint32 Tag=0,RawSize=0,Sum=0;
    FMemory::Memcpy(&Tag,Data.data(),4);
    FMemory::Memcpy(&RawSize,Data.data()+4,4);
    FMemory::Memcpy(&Sum,Data.data()+8,4);
    if(Tag!=CloudTag || RawSize<16 || RawSize>Blob::MaxBytes ||
       Sum!=RivWay::Archive::Check(Data.data()+12,Data.size()-12)) return false;
    Bytes Raw(RawSize,0);
    return FCompression::UncompressMemory(NAME_Zlib,Raw.data(),int64(RawSize),Data.data()+12,int64(Data.size()-12))
        && Out.Decode(Raw.data(),Raw.size(),Owner);
}
bool ReadCloudFile(const char* Name,uint64 Owner,Blob& Out)
{
    auto* Cloud=SteamRemoteStorage();
    if(!Cloud) return false;
    const int N=Cloud->GetFileSize(Name);
    if(N<=0 || N>int(Blob::MaxBytes)) return false;
    Bytes Buffer(size_t(N),0);
    return Cloud->FileRead(Name,Buffer.data(),N)==N && UnpackCloud(Buffer,Owner,Out);
}
bool Preserve(const FString& Directory,Blob& Copy)
{
    const FString Path=Directory/(TEXT("branch-")+LexToString(Copy.token)+TEXT(".rws"));
    return AtomicFile(Path,Copy.Encode());
}
// A two-launch test of the actual asynchronous Steam client path. Use a
// synthetic career with a random test key, no user data and no real slot.
bool VerifyProbe(const FString& Key,bool ReadBack,uint64 Available)
{
    if(Key.Len()!=16) return false;
    for(TCHAR Ch:Key) if(!FChar::IsHexDigit(Ch)) return false;
    Blob Sample,Loaded;
    Sample.token=FCString::Strtoui64(*Key,nullptr,16);
    Sample.number=1;
    Sample.driving=true;
    auto& Profile=Sample.run.profile;
    if(!Profile.Select(1)) return false;
    Profile.Current().levels[3]=4;
    Profile.Current().plate={'R','W','2','8',0,0,0,0};
    Profile.settings={1,true,false,7};
    for(int I=0;I<2;++I)
    {
        auto& Career=Profile.careers[I];
        const bool Law=I!=0;
        if(!Career.Choose(Law,0)) return false;
        const auto Task=Career.lists.Card(Law,0);
        for(const auto& Goal:Task.goals) Career.lists.Report(Law,Goal.kind,Goal.amount,Task.event,3);
        if(!Career.lists.Done(Law,0) || !Career.Choose(Law,3)) return false;
        Career.stars[Task.event]=3;
        Career.bestMs[Task.event]=62536+I*1500;
        Career.medals=1;
        const auto Next=Career.lists.Card(Law,3);
        Career.lists.Report(Law,Next.goals[1].kind,.5*Next.goals[1].amount,Next.event);
    }
    Sample.run.Begin(2,Sample.car);
    Sample.run.phase=RivWay::Phase::Running;
    Sample.run.countdown=0;
    Sample.run.elapsed=16.345;
    Sample.run.cleared=1;
    Sample.run.progress=Sample.run.route.Gate(1)+8;
    Sample.run.route.At(Sample.run.progress).Place(Sample.car,1.5);
    Sample.car.speed=44;
    Sample.run.unbanked=1660;
    const Bytes Expected=Sample.Encode();
    if(!Loaded.Decode(Expected.data(),Expected.size(),0)) return false;
    const FString Slot=TEXT("rivway_qa_")+Key+TEXT(".sav");
    const FTCHARToUTF8 Name(*Slot);
    auto* Client=SteamRemoteStorage();
    if(!ReadBack)
    {
        const auto Packed=PackCloud(Sample.ForCloud());
        UE_LOG(LogTemp,Display,TEXT("RivWay cloud test fixture | bytes=%d careers=2 gate=%d traffic=%d"),
            int(Packed.size()),Sample.run.cleared,RivWay::BotCount);
        if(Client->FileExists(Name.Get()) || Packed.empty() || Packed.size()>Available) return false;
        const auto Handle=Client->FileWriteAsync(Name.Get(),Packed.data(),int32(Packed.size()));
        if(!Handle) return false;
        const double Limit=FPlatformTime::Seconds()+8;
        bool Failed=false;
        while(!SteamUtils()->IsAPICallCompleted(Handle,&Failed) && FPlatformTime::Seconds()<Limit)
            FPlatformProcess::SleepNoStats(.01f);
        RemoteStorageFileWriteAsyncComplete_t Done{};
        if(Failed || !SteamUtils()->GetAPICallResult(Handle,&Done,sizeof(Done),Done.k_iCallback,&Failed)
            || Failed || Done.m_eResult!=k_EResultOK) return false;
    }
    bool Match=ReadCloudFile(Name.Get(),0,Loaded) && Loaded.Encode()==Expected;
    if(Match && ReadBack) Match=Client->FileDelete(Name.Get()) && !Client->FileExists(Name.Get());
    UE_LOG(LogTemp,Display,TEXT("RivWay cloud probe %s | %s"),Match ? TEXT("PASS") : TEXT("FAIL"),
        ReadBack ? TEXT("read on next launch and cleanup") : TEXT("async write"));
    return Match;
}
}

FProgressStore::Blob FProgressStore::Snapshot(const FRivGame& Game,const APadCar& Car)
{
    Blob Data;
    Data.run=Game.Run;
    Data.car=Car.State;
    // Network opponents belong to this lobby, not to the offline save.
    if(Data.run.duel.Human() || Data.run.duel.guestDriver)
    {
        Data.run.Cruise(Data.car);
        if(Data.run.duel.Active()) // Keep a terminal wreck or bust on reload.
        {
            Data.run.duel={};
            Data.run.grid=Data.run.cleared=0;
            Data.run.progress=0.;
            Data.run.route={};
            for(auto& Bot:Data.run.bots)
            {
                Bot.competitor=Bot.finished=false;
                Bot.progress=0.;
            }
        }
    }
    Data.run.partner={};
    Data.driving=!Game.InGarage();
    Data.resume=false; // Legacy save field. Departure always goes through the map.
    Data.garage=Game.LastGarage;
    Data.highView=Car.bHighView;
    Data.camera=Game.CameraMode;
    // Temporary F5 multipliers must not leave invalid durability in a save.
    Data.run.health/=RivWay::balance.armour;
    for(auto& Bot:Data.run.bots) if(Bot.active)
    {
        Bot.health/=RivWay::balance.armour;
        if(Bot.role!=RivWay::Role::Civilian) Bot.cruise/=RivWay::balance.speed;
    }
    Data.showFPS=Car.bShowFPS;
    const int Target=Game.GPS.goal;
    Data.gps=Target<RivWay::EventCount ? Target : -2-(Target-RivWay::EventCount);
    Data.stamp=uint64(FDateTime::UtcNow().GetTicks());
    Data.token=Token();
    return Data;
}
void FProgressStore::Load(FRivGame& Game,APadCar& Car,const Blob& Data)
{
    Serial=Data.token;
    Version=Data.number;
    Data.OpenInGarage(Game.Run,Car.State);
    RivText::Use(Game.Run.profile.settings.language);
    Game.CameraMode=Data.camera;
    Car.bHighView=Data.camera==1;
    Game.LastGarage=Data.garage;
    Car.bShowFPS=Data.showFPS;
    Game.GPS={};
    LastGate=Game.Run.cleared;
    Game.bMapFromRoad=false;
    Game.SelectDestination(Game.Run.profile.Driver().contract ? Game.Run.profile.Driver().contract : Data.garage);
    Game.Navigate(ERivPage::Garage);
}
bool FProgressStore::CloudRead(Blob& Remote,bool& Exists)
{
    if(!CloudEnabled(Account,State)) return false;
    Exists=SteamRemoteStorage()->FileExists(CloudFile);
    if(Exists && !ReadCloudFile(CloudFile,Account,Remote))
    {
        bBlocked=true;
        State=TEXT("Не вдалося прочитати Steam Cloud. Хмарну копію збережено без змін.");
        return false;
    }
    return true;
}
bool FProgressStore::LocalCopy(const Blob& Data,const Bytes& Encoded)
{
    Blob Checked;
    if(!Checked.Decode(Encoded.data(),Encoded.size(),Account) || Checked.token!=Data.token)
    {
        State=TEXT("Помилка перевірки прогресу. Попередню копію збережено.");
        UE_LOG(LogTemp,Error,TEXT("RivWay progress snapshot validation failed | format=%u garage=%d event=%d phase=%d driving=%d"),
            Blob::Version,Data.garage,Data.run.event,int(Data.run.phase),int(Data.driving));
        return false;
    }
    Blob Prior;
    if(bHadSave && ReadLocal(File,Account,Prior) && Prior.token!=Data.token)
    {
        if(!AtomicFile(File+TEXT(".bak"),Prior.Encode())) return false;
    }
    if(!AtomicFile(File,Encoded))
    {
        State=TEXT("Не вдалося записати прогрес на диск");
        UE_LOG(LogTemp,Warning,TEXT("RivWay progress local write failed"));
        return false;
    }
    bHadSave=true;
    return true;
}
void FProgressStore::Complete(uint64 Saved)
{
    CloudHead=Accepted=Saved;
    if(Serial==Saved) Pending.clear();
    FFileHelper::SaveStringToFile(LexToString(Saved),*(File+TEXT(".sync")));
    State=TEXT("Steam Cloud   /   копію прийнято клієнтом Steam");
    SinceCloud=0;
}
void FProgressStore::Open(FRivGame& Game,APadCar& Car)
{
    Account=CurrentPlayer();
    Identity(Game,Account);
    auto& Files=IFileManager::Get();
    Directory=FString(FPlatformProcess::UserSettingsDir())/TEXT("RivWay")/TEXT("Saved")/TEXT("SaveGames")/
              (Account ? LexToString(Account) : FString(TEXT("Offline")));
    Files.MakeDirectory(*Directory,true);
    File=Directory/TEXT("Career.rws");
    Blob Local,Remote;
    FString Marker;
    if(FFileHelper::LoadFileToString(Marker,*(File+TEXT(".sync"))))
        Accepted=FCString::Strtoui64(*Marker,nullptr,10);
    bool HaveLocal=ReadLocal(File,Account,Local);
    const bool Backup=!HaveLocal && ReadLocal(File+TEXT(".bak"),Account,Local);
    if(Backup) { HaveLocal=true; Game.Notify(RIV_TEXT("Відновлено резервну копію профілю"),5); }
    bHadSave=HaveLocal;
    bool HaveCloud=false;
    bOnline=CloudRead(Remote,HaveCloud);
    HaveCloud&=bOnline;
    CloudHead=HaveCloud ? Remote.token : 0;
    const auto Pick=Blob::Choose(HaveLocal ? &Local : nullptr,HaveCloud ? &Remote : nullptr,Accepted);
    if(bOnline) State=TEXT("Steam Cloud   /   доступно");
    if(Pick==Choice::Conflict)
    {
        Alternatives[0]=MakeShared<Blob>(MoveTemp(Local));
        Alternatives[1]=MakeShared<Blob>(MoveTemp(Remote));
        Game.Navigate(ERivPage::Conflict);
    }
    else if(Pick!=Choice::Fresh)
    {
        const bool RemoteNewer=Pick==Choice::Remote;
        auto& Current=RemoteNewer ? Remote : Local;
        Load(Game,Car,Current);
        if(RemoteNewer || Backup)
            if(!LocalCopy(Current,Current.Encode())) Game.Notify(RIV_TEXT("Не вдалося створити локальну копію"),5);
        if(Pick==Choice::Same || RemoteNewer) Complete(Serial);
        else if(Account && !bBlocked) Pending=Current.Encode();
    }
    else if(Files.FileExists(*File))
    {
        // A newer or unreadable format must never be silently overwritten.
        bBlocked=true;
        State=TEXT("Профіль не читається. Запис вимкнено, попередній файл збережено.");
        Game.Notify(State,8);
        Game.SyncText=State;
        return;
    }
    bStarted=true;
    Game.SyncText=State;
    UE_LOG(LogTemp,Display,TEXT("RivWay progress | local=%d remote=%d cloud=%d choice=%d"),
        int(HaveLocal),int(HaveCloud),int(bOnline),int(Pick));
}

void FProgressStore::Resolve(FRivGame& Game,APadCar& Car,int Which)
{
    if(!Disputed() || Which<0 || Which>1) return;
    if(!Preserve(Directory,*Alternatives[0]) || !Preserve(Directory,*Alternatives[1]))
    {
        Game.Notify(RIV_TEXT("Бракує місця для резервних копій"));
        return;
    }
    const uint64 Highest=FMath::Max(Alternatives[0]->number,Alternatives[1]->number);
    Load(Game,Car,*Alternatives[Which]);
    Version=Highest;
    Alternatives[0].Reset();
    Alternatives[1].Reset();
    Save(Game,Car);
    Game.Notify(RIV_TEXT("Профіль відновлено. Обидві попередні копії є на диску."),5);
}
void FProgressStore::Poll()
{
    if(!InFlight || !SteamUtils()) return;
    bool Failed=false;
    if(!SteamUtils()->IsAPICallCompleted(InFlight,&Failed)) return;
    RemoteStorageFileWriteAsyncComplete_t Done{};
    const bool Success=!Failed && SteamUtils()->GetAPICallResult(InFlight,&Done,sizeof(Done),Done.k_iCallback,&Failed)
                       && !Failed && Done.m_eResult==k_EResultOK;
    InFlight=0;
    if(Success) Complete(Writing);
    else
    {
        State=TEXT("Локальна копія   /   повторимо передачу до Steam");
        NextAttempt=20;
    }
}
void FProgressStore::Submit(bool Final)
{
    if(!Account || bBlocked || !bStarted || Pending.empty() || Disputed()) return;
    if(!Final && (InFlight || NextAttempt>0)) return;
    if(!CloudEnabled(Account,State)) { bOnline=false; NextAttempt=30; return; }
    if(Final && InFlight)
    {
        const double Deadline=FPlatformTime::Seconds()+1.5;
        while(InFlight && FPlatformTime::Seconds()<Deadline)
        {
            Poll();
            if(InFlight) FPlatformProcess::SleepNoStats(.01f);
        }
        // Don't allow an older in-flight write to replace a newer one.
        if(InFlight || Pending.empty()) return;
    }
    auto* Cloud=SteamRemoteStorage();
    // Recheck the remote generation before a write. Reconnection or a second
    // computer can have populated the slot since the game was launched.
    Blob Remote;
    bool Exists=false;
    if(!CloudRead(Remote,Exists)) { NextAttempt=30; return; }
    bOnline=true;
    if(Exists && Remote.token==Serial) { Complete(Serial); return; }
    if(Exists && Remote.token!=CloudHead)
    {
        Blob Local;
        if(!Local.Decode(Pending.data(),Pending.size(),Account) ||
           Blob::Choose(&Local,&Remote,Accepted)!=Choice::Local)
        {
            State=TEXT("У Steam є інша версія. Вибір копії при наступному запуску.");
            bBlocked=true;
            return;
        }
        CloudHead=Remote.token;
    }
    Blob Sending;
    if(!Sending.Decode(Pending.data(),Pending.size(),Account)) return;
    const auto Packed=PackCloud(Sending.ForCloud());
    const int32 Length=int32(Packed.size());
    const int Existing=Exists ? FMath::Max(0,Cloud->GetFileSize(CloudFile)) : 0;
    uint64 Total=0,Free=0;
    if(!Length || !Cloud->GetQuota(&Total,&Free) || uint64(Length)>Free+Existing)
    {
        State=TEXT("Локальна копія   /   недостатньо місця у Steam Cloud");
        NextAttempt=45;
        return;
    }
    if(Final)
    {
        if(Cloud->FileWrite(CloudFile,Packed.data(),Length)) Complete(Serial);
        else UE_LOG(LogTemp,Warning,TEXT("RivWay cloud final write failed, kept local copy"));
        return;
    }
    InFlight=Cloud->FileWriteAsync(CloudFile,Packed.data(),Length);
    Writing=Serial;
    if(InFlight) State=TEXT("Steam Cloud   /   передача клієнту Steam…");
    else { State=TEXT("Локальна копія   /   Steam зараз не приймає дані"); NextAttempt=20; }
}
void FProgressStore::Save(FRivGame& Game,APadCar& Car,bool Final)
{
    if(!bStarted || Disputed()) return;
    if(Game.Solo) return;
    auto Data=Snapshot(Game,Car);
    Data.number=Version+1;
    Data.parent=CloudHead ? CloudHead : Accepted;
    Data.account=Account;
    auto BytesOut=Data.Encode();
    if(!LocalCopy(Data,BytesOut))
    {
        Game.Notify(State,4);
        Game.Run.dirty=false;
        SinceDisk=0;
        return;
    }
    Version=Data.number;
    Serial=Data.token;
    LastGate=Game.Run.cleared;
    SinceDisk=0;
    if(Account) Pending=MoveTemp(BytesOut);
    Game.Run.dirty=false;
    if(Final || Game.InGarage() || Game.Page==ERivPage::Results) Submit(Final);
    Game.SyncText=State;
}
void FProgressStore::Tick(FRivGame& Game,APadCar& Car,float Dt)
{
    if(!bStarted || Disputed()) return;
    SinceDisk+=Dt;
    SinceCloud+=Dt;
    CheckTimer-=Dt;
    NextAttempt-=Dt;
    if(CheckTimer<=0)
    {
        CheckTimer=5;
        if(CurrentPlayer()==Account)
        {
            Identity(Game,Account);
            Poll();
        }
        else if(Account) State=TEXT("Профіль зафіксовано. Перезапустіть гру після зміни SteamID.");
    }
    else if(InFlight && CurrentPlayer()==Account) Poll();
    if(!Game.Solo && (Game.Run.dirty || (Game.OnRoad() && (LastGate!=Game.Run.cleared || SinceDisk>=15))))
        Save(Game,Car);
    if(!Pending.empty() && (SinceCloud>=25 || Game.InGarage() || Game.Page==ERivPage::Results))
        Submit(false);
    Game.SyncText=State;
}
bool FProgressStore::Verify(FRivGame& Game,APadCar& Car,bool Cloud)
{
    Blob A=Snapshot(Game,Car),B;
    A.number=1;
    A.account=CurrentPlayer();
    const auto Data=A.Encode();
    const FString Key=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Dir=FPaths::ProjectSavedDir()/TEXT("Tests");
    IFileManager::Get().MakeDirectory(*Dir,true);
    const FString Path=Dir/(TEXT("ProfileTest-")+Key+TEXT(".rws"));
    const auto Packed=PackCloud(A.ForCloud());
    const bool Good=AtomicFile(Path,Data) && ReadLocal(Path,A.account,B) && B.Encode()==Data &&
        UnpackCloud(Packed,A.account,B) && B.Encode()==Data;
    IFileManager::Get().Delete(*Path,false);
    UE_LOG(LogTemp,Display,TEXT("RivWay local profile %s | bytes=%d"),Good ? TEXT("PASS") : TEXT("FAIL"),int(Data.size()));
    if(!Good) return false;
    // Simulate reopening an in-flight save in the isolated test session.
    B.driving=true;
    B.garage=42;
    B.run.Begin(1,B.car);
    B.run.unbanked=731;
    B.gps=1;
    FProgressStore StartupStore;
    StartupStore.Load(Game,Car,B);
    auto Resaved=Snapshot(Game,Car);
    Resaved.number=2;
    const auto Reopened=Resaved.Encode();
    Blob RoundTrip;
    const bool Garage=Game.Page==ERivPage::Garage && !Game.GPS.Active() &&
        Resaved.garage==42 && !Resaved.driving && RoundTrip.Decode(Reopened.data(),Reopened.size(),Resaved.account) &&
        Game.Run.phase==RivWay::Phase::Drive && Game.Run.unbanked==731 &&
        Game.Run.profile.bank==A.run.profile.bank;
    StartupStore.Load(Game,Car,A);
    UE_LOG(LogTemp,Display,TEXT("RivWay garage startup %s"),Garage ? TEXT("PASS") : TEXT("FAIL"));
    if(!Garage || !Cloud) return Garage;
    FString Reason;
    const bool IdentityOK=A.account!=0 && SteamFriends() && SteamFriends()->GetPersonaName() && SteamFriends()->GetPersonaName()[0];
    UE_LOG(LogTemp,Display,TEXT("RivWay Steam identity %s"),IdentityOK ? TEXT("PASS") : TEXT("UNAVAILABLE"));
    if(!CloudEnabled(A.account,Reason))
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay cloud test SKIP | %s"),*Reason);
        return Good;
    }
    // Isolated scratch slot. Never read, replace or remove a real player save.
    auto* Store=SteamRemoteStorage();
    uint64 Total=0,Available=0;
    Store->GetQuota(&Total,&Available);
    const int32 Existing=Store->FileExists(CloudFile) ? FMath::Max(0,Store->GetFileSize(CloudFile)) : 0;
    UE_LOG(LogTemp,Display,TEXT("RivWay cloud quota bytes=%llu free=%llu existing_count=%d career_bytes=%d"),
        Total,Available,Store->GetFileCount(),Existing);
    FString Probe;
    if(FParse::Value(FCommandLine::Get(),TEXT("-RivWayCloudProbe="),Probe))
        return IdentityOK && VerifyProbe(Probe,FParse::Param(FCommandLine::Get(),TEXT("RivWayReadProbe")),Available);
    const FString Slot=TEXT("rivway_qa_")+Key.Left(16)+TEXT(".sav");
    const FTCHARToUTF8 Name(*Slot);
    if(Store->FileExists(Name.Get())) return false;
    UE_LOG(LogTemp,Display,TEXT("RivWay cloud compressed bytes=%d"),int32(Packed.size()));
    if(Packed.size()>Available)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay cloud test SKIP | insufficient spare quota for a separate test slot"));
        return Good;
    }
    const bool Put=Store->FileWrite(Name.Get(),Packed.data(),int32(Packed.size()));
    const bool Get=Put && ReadCloudFile(Name.Get(),A.account,B) && B.Encode()==Data;
    const bool Removed=Put && Store->FileDelete(Name.Get()) && !Store->FileExists(Name.Get());
    const bool OK=Get && Removed && IdentityOK;
    UE_LOG(LogTemp,Display,TEXT("RivWay cloud test %s | client write=%d read=%d cleanup=%d"),
        OK ? TEXT("PASS") : TEXT("FAIL"),int(Put),int(Get),int(Removed));
    return OK;
}
