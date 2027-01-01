#include "DriveLobby.h"
#include "RivText.h"
#include "SharedRoad.h"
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
    static constexpr const char* Protocol="rivway-convoy-18";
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

    FImpl()
    {
        Invitation.Register(this,&FImpl::OnInvite);
        FString Arg;
        if (FParse::Value(FCommandLine::Get(),TEXT("+connect_lobby "),Arg))
            Requested.Store(FCString::Strtoui64(*Arg,nullptr,10));
    }
    ~FImpl()
    {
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
                Out.Add(FJoinableDrive{DisplayName(Id),Id.ConvertToUint64(),Room.ConvertToUint64()});
        }
        Out.Sort([](const FJoinableDrive& A,const FJoinableDrive& B)
        { return A.Name==B.Name ? A.Owner<B.Owner : A.Name<B.Name; });
    }
    void Publish()
    {
        if(!SteamFriends()) return;
        if(Host && Discoverable && Lobby.IsValid() && !Peer.IsValid())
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
            : SteamMatchmaking()->CreateLobby(Discoverable ? k_ELobbyTypeFriendsOnly : k_ELobbyTypePrivate,2);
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
                || MM->GetLobbyMemberLimit(Lobby)!=2)
            { Leave(RIV_TEXT("Помилка налаштування лобі")); return; }
        }
        else if (FCStringAnsi::Strcmp(MM->GetLobbyData(Lobby,"drive100"),Protocol)!=0 ||
            (Expected.IsValid() && Expected!=Owner) || Owner==SteamUser()->GetSteamID() ||
            SteamFriends()->GetFriendRelationship(Owner)!=k_EFriendRelationshipFriend)
        { Leave(RIV_TEXT("Потрібна однакова версія RivWay з другом")); return; }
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
        const int Count=MM->GetNumLobbyMembers(Lobby);
        if (Count<1 || Count>2 || Owner!=MM->GetLobbyOwner(Lobby))
        { Leave(RIV_TEXT("Господар вийшов. Соло")); return; }
        CSteamID Friend;
        bool FoundSelf=false;
        for (int i=0;i<Count;++i)
        {
            const auto Id=MM->GetLobbyMemberByIndex(Lobby,i);
            if (Id==SteamUser()->GetSteamID()) FoundSelf=true;
            else if (SteamFriends()->GetFriendRelationship(Id)==k_EFriendRelationshipFriend) Friend=Id;
        }
        if (!FoundSelf || (!Host && Friend!=Owner) || (Count==2 && !Friend.IsValid()))
        { Leave(RIV_TEXT("Лобі закрито. Соло")); return; }
        if (Friend==Peer) return;
        DropPeer();
        if (!Friend.IsValid()) { Publish(); return; }
        Peer=Friend; SendAt=0;
        Convoy=RivWay::Convoy(Lobby.ConvertToUint64(),Host);
        Name=DisplayName(Peer);
        Publish();
    }
    void Exchange(RivWay::RoadSession& Run,RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Pause)
    {
        if(!Peer.IsValid() || !SteamNetworkingMessages()) return;
        const double Now=FPlatformTime::Seconds();
        auto* Net=SteamNetworkingMessages();
        SteamNetworkingMessage_t* Messages[32];
        const int Count=Net->ReceiveMessagesOnChannel(Channel,Messages,32);
        for(int i=0;i<Count;++i)
        {
            auto* Msg=Messages[i];
            if(Msg->m_identityPeer.GetSteamID()==Peer)
            {
                if(Host && Msg->m_cbSize==sizeof(RivWay::Commands))
                {
                    RivWay::Commands P{};
                    FMemory::Memcpy(&P,Msg->m_pData,sizeof(P));
                    Convoy.ReadKeys(P);
                }
                else if(!Host && Msg->m_cbSize==sizeof(RivWay::SharedFrame))
                {
                    RivWay::SharedFrame P{};
                    FMemory::Memcpy(&P,Msg->m_pData,sizeof(P));
                    Convoy.ReadWorld(P);
                }
                else if(!Host && Msg->m_cbSize==sizeof(RivWay::RoadObjects))
                {
                    RivWay::RoadObjects P{};
                    FMemory::Memcpy(&P,Msg->m_pData,sizeof(P));
                    Convoy.ReadObjects(P);
                }
                else if(!Host && Msg->m_cbSize==sizeof(RivWay::DispatchFrame))
                {
                    RivWay::DispatchFrame P{};
                    FMemory::Memcpy(&P,Msg->m_pData,sizeof(P));
                    Convoy.ReadEquipment(P);
                }
            }
            Msg->Release();
        }
        // The normal road loop has already advanced the host and all AI once.
        if(Host) Convoy.HostStep(Run,Car,Dt,Pause);
        else Convoy.GuestStep(Run,Car,Keys,Dt);
        if(Convoy.pair.silence>20) { Leave(RIV_TEXT("Зв’язок втрачено. Соло")); return; }
        if(Now<SendAt) return;
        SendAt=Now+1.0/30;
        SteamNetworkingIdentity Id{};
        Id.SetSteamID(Peer);
        auto Send=[&](const auto& Frame)
        {
            // Both ends send immediately, implicitly accepting only this lobby peer.
            Net->SendMessageToUser(Id,&Frame,sizeof(Frame),k_nSteamNetworkingSend_UnreliableNoNagle |
                k_nSteamNetworkingSend_AutoRestartBrokenSession,Channel);
        };
        if(Host)
        {
            Send(Convoy.SendWorld(Run,Car,Pause));
            Send(Convoy.SendObjects(Run,Car));
            Send(Convoy.SendEquipment(Run,Car));
        }
        else Send(Convoy.SendKeys(Run,Car,Keys));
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
            else if (Peer.IsValid()) Info(RIV_TEXT("Лобі заповнене   2/2"));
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
        if (Host && !Peer.IsValid() && Discoverable) return RIV_TEXT("ДЛЯ ДРУЗІВ   1/2   /   I   запросити     L   вийти");
        if (!Peer.IsValid()) return RIV_TEXT("ГОСПОДАР   1/2   /   I   запросити     L   вийти");
        if (!Convoy.pair.received || Convoy.pair.silence>2) return RIV_TEXT("З’єднання…   /   L   вийти");
        return Host ? RIV_TEXT("ГОСПОДАР   2/2   /   L   вийти") : RIV_TEXT("ГІСТЬ   2/2   /   L   вийти");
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
