#include "DriveLobby.h"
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
    static constexpr const char* Protocol="rivway-convoy-7";
    TAtomic<uint64> Requested{0};
    CCallbackManual<FImpl,GameLobbyJoinRequested_t> Invitation;
    CSteamID Lobby, Owner, Peer, Joining;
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
        if (Lobby.IsValid() && SteamMatchmaking()) SteamMatchmaking()->LeaveLobby(Lobby);
        Lobby.Clear(); Owner.Clear();
        Cancelled=Call!=0;
        Host=false; ShowDialog=false;
        if (Why) Info(Why);
    }
    void Invite()
    {
        if (!SteamUtils()->IsOverlayEnabled()) { Info(TEXT("Увімкніть оверлей Steam для запрошень")); return; }
        SteamFriends()->ActivateGameOverlayInviteDialog(Lobby);
    }
    void Begin(CSteamID Destination,bool Test)
    {
        Joining=Destination; Cancelled=false;
        Started=FPlatformTime::Seconds();
        NoticeUntil=0;
        ShowDialog=!Test && !Joining.IsValid();
        Call=Joining.IsValid() ? SteamMatchmaking()->JoinLobby(Joining)
            : SteamMatchmaking()->CreateLobby(k_ELobbyTypePrivate,2);
        if (!Call) Info(TEXT("Лобі недоступне. Спробуйте ще раз"));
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
        if (Cancelled) { Leave(TEXT("Створення лобі скасовано")); return; }
        if (!Lobby.IsValid()) { Leave(TEXT("Лобі заповнене або недоступне")); return; }
        Owner=MM->GetLobbyOwner(Lobby);
        if (Host)
        {
            if (Owner!=SteamUser()->GetSteamID() || !MM->SetLobbyData(Lobby,"drive100",Protocol)
                || MM->GetLobbyMemberLimit(Lobby)!=2)
            { Leave(TEXT("Помилка налаштування лобі")); return; }
        }
        else if (FCStringAnsi::Strcmp(MM->GetLobbyData(Lobby,"drive100"),Protocol)!=0 ||
            Owner==SteamUser()->GetSteamID() || SteamFriends()->GetFriendRelationship(Owner)!=k_EFriendRelationshipFriend)
        { Leave(TEXT("Потрібна однакова версія RivWay з другом")); return; }
        NoticeUntil=0; CheckAt=0;
        UE_LOG(LogTemp,Display,TEXT("RivWay lobby | %s ready | limit=%d protocol=%hs"),
            Host ? TEXT("HOST") : TEXT("GUEST"),MM->GetLobbyMemberLimit(Lobby),MM->GetLobbyData(Lobby,"drive100"));
        if (ShowDialog) Invite();
        ShowDialog=false;
    }
    void Members(double Now)
    {
        auto* MM=SteamMatchmaking();
        CheckAt=Now+0.25;
        const int Count=MM->GetNumLobbyMembers(Lobby);
        if (Count<1 || Count>2 || Owner!=MM->GetLobbyOwner(Lobby))
        { Leave(TEXT("Господар вийшов. Соло")); return; }
        CSteamID Friend;
        bool FoundSelf=false;
        for (int i=0;i<Count;++i)
        {
            const auto Id=MM->GetLobbyMemberByIndex(Lobby,i);
            if (Id==SteamUser()->GetSteamID()) FoundSelf=true;
            else if (SteamFriends()->GetFriendRelationship(Id)==k_EFriendRelationshipFriend) Friend=Id;
        }
        if (!FoundSelf || (!Host && Friend!=Owner) || (Count==2 && !Friend.IsValid()))
        { Leave(TEXT("Лобі закрито. Соло")); return; }
        if (Friend==Peer) return;
        DropPeer();
        if (!Friend.IsValid()) return;
        Peer=Friend; SendAt=0;
        Convoy=RivWay::Convoy(Lobby.ConvertToUint64(),Host);
        const char* Nick=SteamFriends()->GetFriendPersonaName(Peer);
        Name=Nick && Nick[0] ? FString(UTF8_TO_TCHAR(Nick)).Replace(TEXT("\n"),TEXT(" ")).Replace(TEXT("\r"),TEXT(" ")) : TEXT("Друг");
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
            }
            Msg->Release();
        }
        // The normal road loop has already advanced the host and all AI once.
        if(Host) Convoy.HostStep(Run,Car,Dt,Pause);
        else Convoy.GuestStep(Run,Car,Keys,Dt);
        if(Convoy.pair.silence>20) { Leave(TEXT("Зв’язок втрачено. Соло")); return; }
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
        if(Host) Send(Convoy.SendWorld(Run,Car,Pause));
        else Send(Convoy.SendKeys(Run,Car,Keys));
    }
    void Control(bool Ask, bool Exit, bool Test)
    {
        const double Now=FPlatformTime::Seconds();
        const CSteamID Request(Requested.Exchange(0));
        if (Exit) Leave(TEXT("Ви вийшли з лобі. Соло"));
        else if (!SteamUser() || !SteamUser()->BLoggedOn() || !SteamNetworkingMessages() ||
            !SteamUtils() || !SteamFriends() || !SteamMatchmaking())
        {
            if (Lobby.IsValid() || Ask) Leave(TEXT("Steam недоступний"));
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
            else if (!Host) Info(TEXT("Запрошує лише господар"));
            else if (Peer.IsValid()) Info(TEXT("Лобі заповнене   2/2"));
            else if (!Test) Invite();
        }
        if (Call && SteamUtils()) Poll();
        if (Lobby.IsValid() && Now>=CheckAt) Members(Now);
    }
    FString Status() const
    {
        const double Now=FPlatformTime::Seconds();
        if (Now<NoticeUntil) return Notice;
        if (Call && Now-Started>15) return TEXT("Очікування Steam   /   L   скасувати");
        if (Call) return Joining.IsValid() ? TEXT("Приєднання до друга…") : TEXT("Створення закритого лобі…");
        if (!Lobby.IsValid()) return TEXT("СОЛО   /   I   запросити друга");
        if (!Peer.IsValid()) return TEXT("ГОСПОДАР   1/2   /   I   запросити     L   вийти");
        if (!Convoy.pair.received || Convoy.pair.silence>2) return TEXT("З’єднання…   /   L   вийти");
        return Host ? TEXT("ГОСПОДАР   2/2   /   L   вийти") : TEXT("ГІСТЬ   2/2   /   L   вийти");
    }
};
FDriveLobby::FDriveLobby() : Impl(MakeUnique<FImpl>()) {}
FDriveLobby::~FDriveLobby()=default;
void FDriveLobby::Control(bool Invite,bool Leave,bool Test)
{ Impl->Control(Invite,Leave,Test); }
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
{ return Impl->Peer.IsValid() && Impl->Convoy.pair.received ? &Impl->Convoy.pair.other : nullptr; }
const RivWay::DriverStyle& FDriveLobby::Style() const { return Impl->Convoy.friendStyle; }
FString FDriveLobby::FriendName() const { return Impl->Name; }
bool FDriveLobby::FriendBoost() const { return Impl->Convoy.peerBoost; }
FString FDriveLobby::Status() const { return Impl->Status(); }
bool FDriveLobby::Active() const { return Impl->Lobby.IsValid() || Impl->Call; }
bool FDriveLobby::Hosting() const { return Impl->Host && Impl->Lobby.IsValid(); }
bool FDriveLobby::Visiting() const { return !Impl->Host && Impl->Lobby.IsValid(); }
bool FDriveLobby::Waiting() const { return Visiting() && Impl->Convoy.waiting; }
