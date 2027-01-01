#include "DriveLobby.h"
#include "RivText.h"
#include "DriverPrediction.h"
#include "Dashboard.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Engine/World.h"
#include "Widgets/SBoxPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
THIRD_PARTY_INCLUDES_START
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
#include "steam/steam_api.h"
#pragma pop_macro("ARRAY_COUNT")
THIRD_PARTY_INCLUDES_END

// Steam's lifetime and callback pump belong to OnlineSubsystemSteam.
struct FDriveLobby::FImpl
{
    static constexpr int Channel=10100;
    static constexpr const char* Protocol="rivway-convoy-19";
    static constexpr const char* RoomKey="rivway_room";
    TAtomic<uint64> Requested{0};
    CCallbackManual<FImpl,GameLobbyJoinRequested_t> Invitation;
    CSteamID Lobby, Owner, Peer, Joining, Expected;
    bool Discoverable=false,Listed=false;
    SteamAPICall_t Call=0;
    bool Host=false, Cancelled=false, ShowDialog=false;
    double CheckAt=0, SendAt=0, NoticeUntil=0, Started=0;
    FString Notice;
    RivWay::Convoy Convoy;
    FString Name;
#include "LobbyGroup.inl"

    explicit FImpl(bool LocalTest=false)
    {
        if(LocalTest) return;
        GConfig->GetInt(TEXT("RivWay.Online"),TEXT("Seats"),Preferred,GGameUserSettingsIni);
        Limit=Preferred=FMath::Clamp(Preferred,2,100);
        GConfig->GetInt(TEXT("RivWay.Online"),TEXT("Checks"),Checks,GGameUserSettingsIni);
        Checks=FMath::Clamp(Checks,0,3);
        Invitation.Register(this,&FImpl::OnInvite);
        FString Arg;
        if (FParse::Value(FCommandLine::Get(),TEXT("+connect_lobby "),Arg))
            Requested.Store(FCString::Strtoui64(*Arg,nullptr,10));
    }
    ~FImpl()
    {
        if(Loopback) return;
        Invitation.Unregister();
        Leave();
    }
    void OnInvite(GameLobbyJoinRequested_t* Data)
    {
        // OSS can dispatch this callback on its worker thread.
        Requested.Store(Data->m_steamIDLobby.ConvertToUint64());
    }
    void Info(const TCHAR* Text)
    {
        Notice=Text;
        NoticeUntil=FPlatformTime::Seconds()+5;
        UE_LOG(LogTemp,Display,TEXT("RivWay lobby | %s"),Text);
    }
    static bool Online()
    {
        return SteamUser() && SteamUser()->BLoggedOn() && SteamNetworkingMessages() &&
               SteamUtils() && SteamFriends() && SteamMatchmaking();
    }
    static FString DisplayName(CSteamID Id)
    {
        const char* Nick=SteamFriends()->GetFriendPersonaName(Id);
        return Nick && Nick[0] ? FString(UTF8_TO_TCHAR(Nick)).Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(" ")) :
            RIV_TEXT("Друг");
    }
    static FString Presence(CSteamID Id)
    {
        return FString(ANSI_TO_TCHAR(Protocol))+TEXT("/")+LexToString(Id.ConvertToUint64());
    }
    static bool Available(CSteamID Friend,CSteamID& Room)
    {
        FriendGameInfo_t Game{};
        if(!Friend.IsValid() || SteamFriends()->GetFriendRelationship(Friend)!=k_EFriendRelationshipFriend ||
           !SteamFriends()->GetFriendGamePlayed(Friend,&Game) || Game.m_gameID.AppID()!=SteamUtils()->GetAppID())
            return false;
        Room=Game.m_steamIDLobby;
        if(!Room.IsValid() || !Room.IsLobby()) return false;
        // Spacewar and unrelated test projects can all use AppID 480. Only
        // offer this build's rooms, published by their actual owner.
        const char* Tag=SteamFriends()->GetFriendRichPresence(Friend,RoomKey);
        return Tag && !FCStringAnsi::Strcmp(Tag,TCHAR_TO_UTF8(*Presence(Room)));
    }
    void List(TArray<FJoinableDrive>& Out) const
    {
        Out.Reset();
        if(!Online()) return;
        const int Count=SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
        for(int I=0;I<Count;++I)
        {
            const auto Id=SteamFriends()->GetFriendByIndex(I,k_EFriendFlagImmediate);
            CSteamID Room;
            if(Available(Id,Room) && Room!=Lobby)
                Out.Add(FJoinableDrive{DisplayName(Id),Id.ConvertToUint64(),Room.ConvertToUint64(),SteamMatchmaking()->GetNumLobbyMembers(Room),SteamMatchmaking()->GetLobbyMemberLimit(Room)});
        }
        Out.Sort([](const FJoinableDrive& A,const FJoinableDrive& B)
        { return A.Name==B.Name ? A.Owner<B.Owner : A.Name<B.Name; });
    }
    void Publish()
    {
        if(!SteamFriends()) return;
        if(Host && Discoverable && Lobby.IsValid() && MemberCount<Limit)
        {
            Listed=SteamFriends()->SetRichPresence(RoomKey,TCHAR_TO_UTF8(*Presence(Lobby)));
            if(!Listed) Info(RIV_TEXT("Лобі створено. Скористайтеся запрошенням"));
        }
        else if(Listed)
        {
            SteamFriends()->SetRichPresence(RoomKey,nullptr);
            Listed=false;
        }
    }
    void ToggleAccess()
    {
        if(!Online()) { Info(RIV_TEXT("Steam недоступний")); return; }
        if(Call) return;
        if(!Lobby.IsValid()) { Begin(CSteamID(),false,true); return; }
        if(!Host) { Info(RIV_TEXT("Доступ змінює господар")); return; }
        if(!SteamMatchmaking()->SetLobbyType(Lobby,Discoverable ? k_ELobbyTypePrivate : k_ELobbyTypeFriendsOnly))
        { Info(RIV_TEXT("Не вдалося змінити доступ")); return; }
        Discoverable=!Discoverable;
        NoticeUntil=0;
        Publish();
    }
    void Join(const FJoinableDrive& Drive)
    {
        if(!Online()) { Info(RIV_TEXT("Steam недоступний")); return; }
        if(Lobby.IsValid() || Call) { Info(RIV_TEXT("Спершу вийдіть із поточного лобі")); return; }
        CSteamID Room;
        const CSteamID Friend(Drive.Owner);
        if(!Available(Friend,Room) || Room.ConvertToUint64()!=Drive.Room)
        { Info(RIV_TEXT("Лобі вже недоступне. Оновіть список")); return; }
        Begin(Room,false);
        Expected=Friend;
    }
    void DropPeer()
    {
        if (Peer.IsValid() && SteamNetworkingMessages())
        {
            SteamNetworkingIdentity Id{};
            Id.SetSteamID(Peer);
            SteamNetworkingMessages()->CloseChannelWithUser(Id,Channel);
        }
        Peer.Clear(); Convoy=RivWay::Convoy(); Name.Reset();
    }
    void Leave(const TCHAR* Why=nullptr)
    {
        ResetGroup();
        DropPeer();
        Discoverable=false;
        Publish();
        Expected.Clear();
        if (Lobby.IsValid() && SteamMatchmaking()) SteamMatchmaking()->LeaveLobby(Lobby);
        Lobby.Clear(); Owner.Clear();
        Cancelled=Call!=0;
        Host=false; ShowDialog=false;
        if (Why) Info(Why);
    }
    void Invite()
    {
        if (!SteamUtils()->IsOverlayEnabled()) { Info(RIV_TEXT("Увімкніть оверлей Steam для запрошень")); return; }
        SteamFriends()->ActivateGameOverlayInviteDialog(Lobby);
    }
    void Begin(CSteamID Destination,bool Test,bool Open=false)
    {
        Joining=Destination; Cancelled=false;
        Expected.Clear();
        Discoverable=Open && !Joining.IsValid();
        Started=FPlatformTime::Seconds();
        NoticeUntil=0;
        ShowDialog=!Test && !Joining.IsValid() && !Open;
        Call=Joining.IsValid() ? SteamMatchmaking()->JoinLobby(Joining)
            : SteamMatchmaking()->CreateLobby(Discoverable ? k_ELobbyTypeFriendsOnly : k_ELobbyTypePrivate,Limit);
        if (!Call) Info(RIV_TEXT("Лобі недоступне. Спробуйте ще раз"));
    }
    template<class T> bool Result(T& Value)
    {
        bool Failed=false;
        return SteamUtils()->GetAPICallResult(Call,&Value,sizeof(T),T::k_iCallback,&Failed) && !Failed;
    }
    void Poll()
    {
        bool Failed=false;
        if (!SteamUtils()->IsAPICallCompleted(Call,&Failed)) return;
        ISteamMatchmaking* MM=SteamMatchmaking();
        Host=!Joining.IsValid();
        if (Host)
        {
            LobbyCreated_t Out{};
            if (!Failed && Result(Out) && Out.m_eResult==k_EResultOK)
                Lobby=CSteamID(Out.m_ulSteamIDLobby);
        }
        else
        {
            LobbyEnter_t Out{};
            if (!Failed && Result(Out) && Out.m_EChatRoomEnterResponse==k_EChatRoomEnterResponseSuccess
                && Out.m_ulSteamIDLobby==Joining.ConvertToUint64()) Lobby=Joining;
        }
        Call=0;
        if (Cancelled) { Leave(RIV_TEXT("Створення лобі скасовано")); return; }
        if (!Lobby.IsValid()) { Leave(RIV_TEXT("Лобі заповнене або недоступне")); return; }
        Owner=MM->GetLobbyOwner(Lobby);
        if (Host)
        {
            if (Owner!=SteamUser()->GetSteamID() || !MM->SetLobbyData(Lobby,"drive100",Protocol)
                || MM->GetLobbyMemberLimit(Lobby)!=Limit)
            { Leave(RIV_TEXT("Помилка налаштування лобі")); return; }
        }
        else if (FCStringAnsi::Strcmp(MM->GetLobbyData(Lobby,"drive100"),Protocol)!=0 ||
            (Expected.IsValid() && Expected!=Owner) || Owner==SteamUser()->GetSteamID() ||
            SteamFriends()->GetFriendRelationship(Owner)!=k_EFriendRelationshipFriend)
        { Leave(RIV_TEXT("Потрібна однакова версія RivWay з другом")); return; }
        Limit=MM->GetLobbyMemberLimit(Lobby);
        if(Limit<2 || Limit>RivWay::Group::Capacity) { Leave(RIV_TEXT("Лобі недоступне. Спробуйте ще раз")); return; }
        NoticeUntil=0; CheckAt=0;
        UE_LOG(LogTemp,Display,TEXT("RivWay lobby | %s ready | limit=%d protocol=%hs"),
            Host ? TEXT("HOST") : TEXT("GUEST"),MM->GetLobbyMemberLimit(Lobby),MM->GetLobbyData(Lobby,"drive100"));
        Publish();
        if (ShowDialog) Invite();
        ShowDialog=false;
    }
    void Members(double Now)
    {
        auto* MM=SteamMatchmaking();
        CheckAt=Now+0.25;
        SyncMembers(MM);
    }
    void Exchange(RivWay::RoadSession& Run,RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Pause)
    {
        PlayGroup(Run,Car,Keys,Dt,Pause);
    }
    void Control(bool Ask, bool Exit, bool Test)
    {
        const double Now=FPlatformTime::Seconds();
        const CSteamID Request(Requested.Exchange(0));
        if (Exit) Leave(RIV_TEXT("Ви вийшли з лобі. Соло"));
        else if (!Online())
        {
            if (Lobby.IsValid() || Call || Ask) Leave(RIV_TEXT("Steam недоступний"));
            return;
        }
        else if (!Call && !Test && Request.IsValid() && Request.IsLobby() && Request!=Lobby)
        {
            Leave();
            Begin(Request,false);
        }
        else if (Ask && !Call)
        {
            if (!Lobby.IsValid()) Begin(CSteamID(),Test);
            else if (!Host) Info(RIV_TEXT("Запрошує лише господар"));
            else if (MemberCount>=Limit) Info(RIV_TEXT("Лобі заповнене"));
            else if (!Test) Invite();
        }
        if (Call && SteamUtils()) Poll();
        if (Lobby.IsValid() && Now>=CheckAt) Members(Now);
    }
    FString Status() const
    {
        const double Now=FPlatformTime::Seconds();
        if (Now<NoticeUntil) return Notice;
        if (Call && Now-Started>15) return RIV_TEXT("Очікування Steam   /   L   скасувати");
        if (Call) return Joining.IsValid() ? RIV_TEXT("Приєднання до друга…") : RIV_TEXT("Створення лобі…");
        if (!Online()) return RIV_TEXT("Steam поза мережею");
        if (!Lobby.IsValid()) return RIV_TEXT("СОЛО   /   I   запросити друга");
        const auto Tag=Host ? (Discoverable ? RIV_TEXT("Для друзів") : RIV_TEXT("Лише за запрошенням")) : RIV_TEXT("Ви гість");
        return FString::Printf(TEXT("%s   %d / %d     •     T   %s"),Tag,MemberCount,Limit,RIV_TEXT("Чат лобі"));
    }
};
FDriveLobby::FDriveLobby() : Impl(MakeUnique<FImpl>()) {}
FDriveLobby::~FDriveLobby()=default;
void FDriveLobby::Control(bool Invite,bool Leave,bool Test)
{ Impl->Control(Invite,Leave,Test); }
void FDriveLobby::FindDrives(TArray<FJoinableDrive>& Out) const { Impl->List(Out); }
void FDriveLobby::Join(const FJoinableDrive& Drive) { Impl->Join(Drive); }
void FDriveLobby::ToggleAccess() { Impl->ToggleAccess(); }
bool FDriveLobby::FriendsOnly() const { return Hosting() && Impl->Discoverable; }
bool FDriveLobby::Online() const { return FImpl::Online(); }
void FDriveLobby::Play(RivWay::RoadSession& Session,RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Pause)
{ Impl->Exchange(Session,Car,Keys,Dt,Pause); }
void FDriveLobby::Tick(RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Invite,bool Leave,bool Test)
{
    // Solo diagnostic track. The main game uses Control and Play separately.
    Control(Invite,Leave,Test);
    if(Keys.reset) Car.ResetToRoad();
    else Car.Update(Dt,Keys.gas,Keys.turn,Keys.brake,Keys.tune);
}
const RivWay::Car* FDriveLobby::Other() const
{ return !Waiting() && !Parked() && Impl->Peer.IsValid() && Impl->Convoy.pair.received ? &Impl->Convoy.pair.other : nullptr; }
const RivWay::DriverStyle& FDriveLobby::Style() const { return Impl->Convoy.friendStyle; }
FString FDriveLobby::FriendName() const { return Impl->Name; }
double FDriveLobby::FriendCondition() const
{
    const auto& Session=Impl->Convoy;
    return Hosting() ? Session.support.health/Session.support.profile.Specs().armour : Session.frame.condition/255.;
}
bool FDriveLobby::FriendBoost() const { return Impl->Convoy.peerBoost; }
RivWay::AirPose FDriveLobby::FriendBody() const { return Impl->Convoy.FriendBody(); }
bool FDriveLobby::FriendLights() const { return Impl->Convoy.peerLights; }
void FDriveLobby::Lights(bool On) { Impl->Convoy.lights=On; }
double FDriveLobby::SceneTime(double Local)
{ return Impl->Peer.IsValid() ? Impl->Convoy.SceneTime(Local) : Local; }
RivWay::IslandMotion& FDriveLobby::Wind() { return Impl->Convoy.objects.wind; }
void FDriveLobby::Deploy(RivWay::RoadSession& Session,const RivWay::Car& Car,int Slot)
{
    auto& C=Impl->Convoy;
    if(C.pair.host) Session.Activate(Slot,Car);
    else if(Other())
    {
        C.key.target=RivWay::ChallengeKey::Device;
        C.key.accept=uint8_t(Slot);
        ++C.key.serial;
    }
}
bool FDriveLobby::Challenge(RivWay::RoadSession& Session,RivWay::Car& Car)
{ return Other() && Impl->Convoy.Challenge(Session,Car); }
int FDriveLobby::DuelTarget(const RivWay::RoadSession& Session,const RivWay::Car& Car) const
{ return Other() ? Impl->Convoy.Prompt(Session,Car) : Session.DuelOpponent(Car); }
double FDriveLobby::Invitation() const
{ return Other() ? Impl->Convoy.remaining*(Impl->Convoy.Sent() ? -1. : 1.) : 0.; }
bool FDriveLobby::TakeResult(RivWay::Reward& Result) { return Impl->Convoy.TakeResult(Result); }
void FDriveLobby::Park(bool Enter) { if(Visiting()) Impl->Convoy.wantGarage=Enter; }
bool FDriveLobby::Parked() const { return Impl->Convoy.parked; }
FString FDriveLobby::Status() const { return Impl->Status(); }
bool FDriveLobby::Active() const { return Impl->Lobby.IsValid() || Impl->Call; }
bool FDriveLobby::Hosting() const { return Impl->Host && Impl->Lobby.IsValid(); }
bool FDriveLobby::Visiting() const { return !Impl->Host && Impl->Lobby.IsValid(); }
bool FDriveLobby::Waiting() const { return Visiting() && Impl->Convoy.waiting; }

bool FDriveLobby::SetLimit(int Count)
{
    if(Count<2 || Count>RivWay::Group::Capacity || Impl->Call) return false;
    if(Impl->Lobby.IsValid())
    {
        auto* MM=SteamMatchmaking();
        if(!Hosting() || !MM || Count<MM->GetNumLobbyMembers(Impl->Lobby) ||
           !MM->SetLobbyMemberLimit(Impl->Lobby,Count)) return false;
    }
    Impl->Limit=Impl->Preferred=Count;
    Impl->Publish();
    return true;
}
int FDriveLobby::Members() const { return Impl->MemberCount; }
void FDriveLobby::Roster(TArray<FString>& Names,TArray<bool>& Accepted) const
{
    Names.Reset(); Accepted.Reset();
    for(const auto& Member:Impl->Names)
    {
        if(Member.Key==Impl->Self) continue;
        Names.Add(Member.Value);
        Accepted.Add(Impl->Offer.Has(Member.Key));
    }
}
int FDriveLobby::Capacity() const { return Impl->Limit; }
const TArray<FRivDriver>& FDriveLobby::Drivers() const { return Impl->Drivers; }
bool FDriveLobby::Connected() const { return Impl->Peer.IsValid() && Impl->Lobby.IsValid(); }
void FDriveLobby::InviteEvent(int Event)
{
    if(!Connected() || FPlatformTime::Seconds()<Impl->NextInvite || Impl->Leader) return;
    Impl->NextInvite=FPlatformTime::Seconds()+2.;
    FImpl::Msg M{}; M.kind=FImpl::Kind::Invite; M.event=Event;
    Impl->Request(M);
}
bool FDriveLobby::StartEvent(RivWay::RoadSession& Run,RivWay::Car& Car,int Event)
{
    if(!Connected()) return Run.StartEvent(Event,Car);
    if(!RivWay::Group::CanEnter(Run,Event,Car)) return false;
    if(Hosting()) return Impl->StartGroup(Run,Car,Event,Impl->Self);
    FImpl::Msg M{}; M.kind=FImpl::Kind::Start; M.event=Event;
    Impl->Request(M);
    return true;
}
int FDriveLobby::PendingEvent() const
{
    return Connected() && !Impl->Reply && Impl->Offer.sender!=Impl->Self &&
        Impl->Offer.until>FPlatformTime::Seconds() ? Impl->Offer.event : 0;
}
int FDriveLobby::InvitedEvent() const
{
    return Connected() && Impl->Offer.sender==Impl->Self ? Impl->Offer.event : 0;
}
int FDriveLobby::Respond(bool Accept)
{
    if(!PendingEvent()) return 0;
    FImpl::Msg M{}; M.event=Impl->Offer.event; M.serial=Impl->Offer.serial;
    M.kind=Accept ? FImpl::Kind::Accept : FImpl::Kind::Decline;
    Impl->Request(M);
    Impl->Reply=Accept ? 1 : -1;
    return M.event;
}
FString FDriveLobby::Accepted() const
{
    const auto& Offer=Impl->Offer;
    FString Label=RivText::Format(TEXT("Прийняли %d / %d"),Offer.count,FMath::Max(0,Members()-1));
    // Rotate names in HUD-sized pages. The online panel also marks each
    // participant who accepted, independently of the chat history length.
    const int Page=int((300.-FMath::Max(0.,Offer.until-FPlatformTime::Seconds()))/3.)%FMath::Max(1,(Offer.count+2)/3);
    for(int I=Page*3;I<FMath::Min(Offer.count,Page*3+3);++I)
        Label+=TEXT("   ")+Impl->Names.FindRef(Offer.going[I]).Left(16);
    if(Offer.count>3) Label+=TEXT("   …");
    return Label;
}
const TArray<FString>& FDriveLobby::ChatLines() const { return Impl->Lines; }
double FDriveLobby::ChatTime() const { return FPlatformTime::Seconds()-Impl->LastLine; }
bool FDriveLobby::InputOpen() const { return Impl->InputLayer.IsValid(); }
bool FDriveLobby::HandleChat(APlayerController* PC) { return Impl->ChatInput(PC); }
bool FDriveLobby::SetChecks(int Mode)
{
    if(Visiting() || Mode<0 || Mode>3) return false;
    Impl->Checks=Mode;
    return true;
}
int FDriveLobby::Checks() const { return Visiting() ? Impl->Convoy.frame.checks : Impl->Checks; }

// Run the real host roster, start and snapshot paths without contacting Steam.
bool FDriveLobby::CheckGroup()
{
    for(const bool WithOwner:{true,false})
    {
        auto Test=MakeUnique<FImpl>(true);
        auto& H=*Test;
        auto World=MakeUnique<RivWay::RoadSession>();
        RivWay::Car Local;
        World->Begin(0,Local);
        const auto Gate=RivWay::StartLine(1);
        Gate.Ahead(WithOwner ? 0. : 170.).Place(Local,0.);
        const uint64 Room=777;
        auto User=[](uint32 Index){ return CSteamID(Index,k_EUniversePublic,k_EAccountTypeIndividual); };
        const uint64 First=User(2).ConvertToUint64(), Other=User(3).ConvertToUint64(), Outside=User(4).ConvertToUint64();
        int FrameCount=0, Lines=0, Batches=0;
        bool OK=true;
        H.Loopback=[&](uint64 Id,const void* Payload,int Bytes)
        {
            if(Bytes==sizeof(RivWay::SharedFrame))
            {
                const auto& Frame=*static_cast<const RivWay::SharedFrame*>(Payload);
                OK&=Frame.Valid() && Frame.checks==2;
                if(Id==Outside)
                    OK&=!Frame.groupSize && !Frame.event && Frame.phase==int(RivWay::Phase::Drive);
                else
                    OK&=Frame.groupSize==2+int(WithOwner) && Frame.event==1 &&
                        Frame.grid==6-Frame.groupSize && Frame.phase==int(RivWay::Phase::Intro);
                ++FrameCount;
            }
            else if(Bytes==sizeof(FImpl::Msg)) ++Lines;
            else if(Bytes!=sizeof(RivWay::DispatchFrame) && Bytes!=sizeof(RivWay::RoadObjects))
            {
                const auto& Batch=*static_cast<const RivWay::Group::Batch*>(Payload);
                OK&=Batch.Valid(Room,Bytes) && Batch.count==2;
                ++Batches;
            }
        };
        H.MemberCount=4; H.Host=true; H.Owner=User(1); H.Self=H.Owner.ConvertToUint64();
        H.Peer=User(2); H.Lobby=CSteamID(Room); H.Convoy=RivWay::Convoy(Room,true);
        for(const uint64 Id:{Other,Outside}) H.Additional.Add(Id,MakeShared<RivWay::Convoy>(Room,true));
        for(const uint64 Id:{First,Other,Outside})
        {
            auto* Link=H.FindLink(Id);
            if(!Link) return false;
            auto Client=MakeUnique<RivWay::Convoy>(Room,false);
            Gate.Ahead(Id==First ? -8. : Id==Other ? 8. : 80.).Place(Link->pair.other,1.);
            Link->first=false;
            if(!Link->ReadKeys(Client->SendKeys(*World,Link->pair.other,{}))) return false;
        }
        FImpl::Msg M{};
        M.author=Other; M.room=Room; M.kind=FImpl::Kind::Invite; M.event=1;
        H.ReceiveMessage(M,First,*World,Local,false);
        if(H.Offer.sender!=First || Lines!=3) return false;
        M.serial=H.Offer.serial; M.kind=FImpl::Kind::Accept;
        H.ReceiveMessage(M,Other,*World,Local,false);
        if(!H.Offer.Has(Other) || Lines!=6) return false;
        M.kind=FImpl::Kind::Start;
        H.ReceiveMessage(M,Outside,*World,Local,false);
        if(H.Leader) return false;
        H.ReceiveMessage(M,Other,*World,Local,false);
        if(H.Leader!=(WithOwner ? H.Self : Other) || Lines!=9) return false;
        H.PlayGroup(*World,Local,{},.016,false);
        if(!OK || FrameCount!=3 || Batches!=3 || (WithOwner ? World->phase!=RivWay::Phase::Intro :
           World->phase!=RivWay::Phase::Drive)) return false;
    }
    return true;
}
