#include "DriveLobby.h"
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
    static constexpr const char* Protocol="rivway-island-1";
    TAtomic<uint64> Requested{0};
    CCallbackManual<FImpl,GameLobbyJoinRequested_t> Invitation;
    CSteamID Lobby, Owner, Peer, Joining;
    SteamAPICall_t Call=0;
    bool Host=false, Cancelled=false, ShowDialog=false;
    double CheckAt=0, SendAt=0, NoticeUntil=0, Started=0;
    FString Notice;
    RivWay::Pair Pair;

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
        Peer.Clear(); Pair=RivWay::Pair();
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
        if (!SteamUtils()->IsOverlayEnabled()) { Info(TEXT("Enable the Steam Overlay to invite")); return; }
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
        if (!Call) Info(TEXT("Lobby unavailable  /  Try again"));
    }
    template<class T> bool Result(T& Value)
    {
        bool Failed=false;
        return SteamUtils()->GetAPICallResult(Call,&Value,sizeof(T),T::k_iCallback,&Failed) && !Failed;
    }
    void Poll(RivWay::Car& Car)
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
        if (Cancelled) { Leave(TEXT("Lobby cancelled")); return; }
        if (!Lobby.IsValid()) { Leave(TEXT("Lobby full or unavailable")); return; }
        Owner=MM->GetLobbyOwner(Lobby);
        if (Host)
        {
            if (Owner!=SteamUser()->GetSteamID() || !MM->SetLobbyData(Lobby,"drive100",Protocol)
                || MM->GetLobbyMemberLimit(Lobby)!=2)
            { Leave(TEXT("Could not configure lobby")); return; }
        }
        else if (FCStringAnsi::Strcmp(MM->GetLobbyData(Lobby,"drive100"),Protocol)!=0 ||
            Owner==SteamUser()->GetSteamID() || SteamFriends()->GetFriendRelationship(Owner)!=k_EFriendRelationshipFriend)
        { Leave(TEXT("Use the same RivWay build as your friend")); return; }
        Car=RivWay::Pair::Start(Host);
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
        { Leave(TEXT("Host left  /  Solo drive")); return; }
        CSteamID Friend;
        bool FoundSelf=false;
        for (int i=0;i<Count;++i)
        {
            const auto Id=MM->GetLobbyMemberByIndex(Lobby,i);
            if (Id==SteamUser()->GetSteamID()) FoundSelf=true;
            else if (SteamFriends()->GetFriendRelationship(Id)==k_EFriendRelationshipFriend) Friend=Id;
        }
        if (!FoundSelf || (!Host && Friend!=Owner) || (Count==2 && !Friend.IsValid()))
        { Leave(TEXT("Lobby closed  /  Solo drive")); return; }
        if (Friend==Peer) return;
        DropPeer();
        if (!Friend.IsValid()) return;
        Peer=Friend; SendAt=0;
        Pair=RivWay::Pair(Lobby.ConvertToUint64(),Host);
        Pair.other=RivWay::Pair::Start(!Host);
    }
    void Exchange(RivWay::Car& Car, RivWay::Input Keys, double Dt, double Now)
    {
        ISteamNetworkingMessages* Net=SteamNetworkingMessages();
        SteamNetworkingMessage_t* Messages[32];
        const int Count=Net->ReceiveMessagesOnChannel(Channel,Messages,32);
        for (int i=0;i<Count;++i)
        {
            auto* Msg=Messages[i];
            RivWay::Packet P;
            if (Msg->m_identityPeer.GetSteamID()==Peer && Msg->m_cbSize==int(sizeof(P)))
            {
                FMemory::Memcpy(&P,Msg->m_pData,sizeof(P));
                Pair.Read(P);
            }
            Msg->Release();
        }
        Pair.Step(Car,Keys,Dt);
        if (Pair.silence>20) { Leave(TEXT("Connection timed out  /  Solo drive")); return; }
        if (Now<SendAt) return;
        SendAt=Now+1.0/30;
        SteamNetworkingIdentity Id{};
        Id.SetSteamID(Peer);
        const auto P=Pair.Send(Car,Keys);
        // Both ends send immediately, implicitly accepting only this lobby peer.
        Net->SendMessageToUser(Id,&P,sizeof(P),k_nSteamNetworkingSend_UnreliableNoNagle |
            k_nSteamNetworkingSend_AutoRestartBrokenSession,Channel);
    }
    void Tick(RivWay::Car& Car, RivWay::Input Keys, double Dt, bool Ask, bool Exit, bool Test)
    {
        const double Now=FPlatformTime::Seconds();
        const CSteamID Request(Requested.Exchange(0));
        if (Exit) Leave(TEXT("Left lobby  /  Solo drive"));
        else if (!SteamUser() || !SteamUser()->BLoggedOn() || !SteamNetworkingMessages() ||
            !SteamUtils() || !SteamFriends() || !SteamMatchmaking())
        {
            if (Lobby.IsValid() || Ask) Leave(TEXT("Steam unavailable"));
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
            else if (!Host) Info(TEXT("Only the host can invite"));
            else if (Peer.IsValid()) Info(TEXT("Lobby full  /  2 of 2"));
            else if (!Test) Invite();
        }
        if (Call && SteamUtils()) Poll(Car);
        if (Lobby.IsValid() && Now>=CheckAt) Members(Now);
        if (Peer.IsValid()) Exchange(Car,Keys,Dt,Now);
        else if (Keys.reset) Car=Host ? RivWay::Pair::Start(true) : RivWay::Car{};
        else Car.Update(Dt,Keys.gas,Keys.turn,Keys.brake,Keys.tune);
    }
    FString Status() const
    {
        const double Now=FPlatformTime::Seconds();
        if (Now<NoticeUntil) return Notice;
        if (Call && Now-Started>15) return TEXT("Steam is slow  /  L  Cancel");
        if (Call) return Joining.IsValid() ? TEXT("Joining friend...") : TEXT("Creating private lobby...");
        if (!Lobby.IsValid()) return TEXT("SOLO     /     I   Invite a friend");
        if (!Peer.IsValid()) return TEXT("HOST   1/2     /     I   Invite     L   Leave");
        if (!Pair.received || Pair.silence>2) return TEXT("Connecting...     /     L   Leave");
        return Host ? TEXT("HOST   2/2     /     L   Leave") : TEXT("GUEST   2/2     /     L   Leave");
    }
};
FDriveLobby::FDriveLobby() : Impl(MakeUnique<FImpl>()) {}
FDriveLobby::~FDriveLobby()=default;
void FDriveLobby::Tick(RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Invite,bool Leave,bool Test)
{ Impl->Tick(Car,Keys,Dt,Invite,Leave,Test); }
const RivWay::Car* FDriveLobby::Other() const
{ return Impl->Peer.IsValid() && Impl->Pair.received ? &Impl->Pair.other : nullptr; }
FString FDriveLobby::Status() const { return Impl->Status(); }
bool FDriveLobby::Hosting() const { return Impl->Host && Impl->Lobby.IsValid(); }
