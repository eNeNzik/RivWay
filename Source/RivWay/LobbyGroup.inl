// Included in FDriveLobby::FImpl. All Steam reads and writes run on the game thread.
    using Msg=RivWay::Group::Message;
    using Kind=RivWay::Group::Kind;
    using CarState=RivWay::Car;
    using RunState=RivWay::RoadSession;
    using Link=RivWay::Convoy;
    using Snapshot=RivWay::Group::Neighbour;
    int Limit=RivWay::Group::DefaultSeats,MemberCount=1,Preferred=RivWay::Group::DefaultSeats;
    int Checks=2;
    TMap<uint64,RivWay::Group::Audit> Audits;
    RivWay::Group::Prediction Prediction;
    TMap<uint64,TSharedPtr<Link>> Additional;
    TMap<uint64,FString> Names;
    TArray<FRivDriver> Drivers;
    TArray<FString> Lines;
    TMap<uint64,double> NextText;
    RivWay::Group::Invite Offer;
    uint32 OfferSerial=0,Sequence=0;
    uint64 Self=0,Leader=0;
    int Reply=0;
    double LastLine=-100.,NextRoster=0.,NextInvite=0.;
    TUniquePtr<RunState> Away;
    struct FRemote { Snapshot Target{}; CarState Visible; double Seen=0.; uint32 Sequence=0; };
    TMap<uint64,FRemote> Remotes;

    // Keep the original owner/guest stream and a separate, equally validated
    // stream per additional guest. Do not reset a continuing driver's link.
    Link* FindLink(uint64 Id)
    {
        if(!Id) return nullptr;
        if(Peer.ConvertToUint64()==Id) return &Convoy;
        if(auto* Found=Additional.Find(Id)) return Found->Get();
        return nullptr;
    }
    template<typename Func> void Each(Func Visit)
    {
        if(Peer.IsValid()) Visit(Peer.ConvertToUint64(),Convoy);
        for(auto& Entry:Additional) Visit(Entry.Key,*Entry.Value);
    }
    void ClosePeer(uint64 Who)
    {
        if(!SteamNetworkingMessages()) return;
        SteamNetworkingIdentity Id{}; Id.SetSteamID(CSteamID(Who));
        SteamNetworkingMessages()->CloseChannelWithUser(Id,Channel);
    }
    void ResetGroup()
    {
        for(const auto& Entry:Additional) ClosePeer(Entry.Key);
        Audits.Reset(); Prediction={};
        Additional.Reset(); Names.Reset(); Remotes.Reset(); Drivers.Reset(); NextText.Reset();
        Lines.Reset(); Offer={}; Reply=0; Away.Reset(); Leader=Self=0; MemberCount=1;
        Limit=Preferred; NextInvite=NextRoster=0.;
        CloseInput();
    }
    void SyncMembers(ISteamMatchmaking* MM)
    {
        const int Count=MM->GetNumLobbyMembers(Lobby);
        Self=SteamUser()->GetSteamID().ConvertToUint64();
        Limit=MM->GetLobbyMemberLimit(Lobby);
        if(Count<1 || Count>Limit || Limit>RivWay::Group::Capacity || Limit<2 || Owner!=MM->GetLobbyOwner(Lobby))
        { Leave(RIV_TEXT("Господар вийшов. Соло")); return; }
        TSet<uint64> Live;
        for(int I=0;I<Count;++I)
        {
            const auto Id=MM->GetLobbyMemberByIndex(Lobby,I);
            if(!Id.IsValid()) continue;
            const auto Key=Id.ConvertToUint64();
            Live.Add(Key);
            if(!Names.Contains(Key)) Names.Add(Key,DisplayName(Id));
        }
        if(!Live.Contains(Self) || !Live.Contains(Owner.ConvertToUint64()))
        { Leave(RIV_TEXT("Лобі закрито. Соло")); return; }
        for(auto It=Names.CreateIterator();It;++It) if(!Live.Contains(It.Key()))
        {
            const uint64 Id=It.Key();
            Audits.Remove(Id); Offer.Remove(Id); Remotes.Remove(Id); NextText.Remove(Id);
            if(Additional.Remove(Id)) ClosePeer(Id);
            It.RemoveCurrent();
        }
        if(Peer.IsValid() && !Live.Contains(Peer.ConvertToUint64()))
        {
            DropPeer();
            if(!Additional.IsEmpty())
            {
                auto It=Additional.CreateIterator();
                Peer=CSteamID(It.Key()); Convoy=MoveTemp(*It.Value()); It.RemoveCurrent();
                Name=Names.FindRef(Peer.ConvertToUint64());
            }
        }
        for(uint64 Key:Live)
        {
            if(Self==Key || (!Host && Key!=Owner.ConvertToUint64()) || FindLink(Key)) continue;
            if(!Peer.IsValid())
            {
                Peer=CSteamID(Key); Name=Names.FindRef(Key); SendAt=0;
                Convoy=Link(Lobby.ConvertToUint64(),Host);
            }
            else Additional.Add(Key,MakeShared<Link>(Lobby.ConvertToUint64(),true));
        }
        if(MemberCount!=Count) { MemberCount=Count; Publish(); }
    }
    TFunction<void(uint64,const void*,int)> Loopback;
    void Send(uint64 Who,const void* Data,int Bytes,bool Reliable=false)
    {
        if(Loopback) { Loopback(Who,Data,Bytes); return; }
        auto* Net=SteamNetworkingMessages();
        if(!Net || !Who || Who==Self) return;
        SteamNetworkingIdentity Dest{}; Dest.SetSteamID(CSteamID(Who));
        const int Mode=Reliable ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_UnreliableNoNagle;
        Net->SendMessageToUser(Dest,Data,Bytes,Mode|k_nSteamNetworkingSend_AutoRestartBrokenSession,Channel);
    }
    void Line(const FString& Text)
    {
        if(Lines.Num()>=32) Lines.RemoveAt(0);
        Lines.Add(Text); LastLine=FPlatformTime::Seconds();
    }
    void Announce(const Msg& M)
    {
        const auto Sender=Names.FindRef(M.author);
        switch(M.kind)
        {
            case Kind::Text:
            {
                FString Value=UTF8_TO_TCHAR(M.text);
                Value.ReplaceInline(TEXT("\n"),TEXT(" ")); Value.ReplaceInline(TEXT("\r"),TEXT(" "));
                Value.LeftInline(120);
                Line(Sender+TEXT("   ·   ")+Value);
                break;
            }
            case Kind::Invite:
                Offer={}; Reply=0;
                Offer.event=M.event; Offer.sender=M.author; Offer.serial=M.serial;
                Offer.until=FPlatformTime::Seconds()+300.;
                Line(Sender+TEXT("   •   ")+RIV_TEXT("Запрошення на подію")+TEXT("   /   ")+RivHUD::Events[M.event]);
                break;
            case Kind::Accept: case Kind::Decline:
                if(!Offer.Respond(M,FPlatformTime::Seconds())) return;
                if(M.author==Self) Reply=M.kind==Kind::Accept ? 1 : -1;
                Line(Sender+TEXT("   •   ")+(M.kind==Kind::Accept ? RIV_TEXT("Запрошення прийнято") : RIV_TEXT("Запрошення відхилено")));
                break;
            case Kind::Clear:
                Offer={}; Reply=0;
                Line(FString(RIV_TEXT("Старт події"))+TEXT("   /   ")+RivHUD::Events[M.event]);
                break;
            default: return;
        }
        if(Host) Each([&](uint64 Id,Link&) { Send(Id,&M,sizeof(M),true); });
    }
    void Request(Msg M)
    {
        if(!Self || !Peer.IsValid()) return;
        M.room=Lobby.ConvertToUint64(); M.author=Self;
        if(!M.Valid(M.room)) return;
        if(!Host) { Send(Owner.ConvertToUint64(),&M,sizeof(M),true); return; }
        if(M.kind==Kind::Invite) M.serial=++OfferSerial;
        Announce(M);
    }
    // A Slate edit box uses the active keyboard layout, including Cyrillic.
    TSharedPtr<SWidget> InputLayer;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    struct FChatDraft { bool Done=false; FString Value; };
    TSharedPtr<FChatDraft> Draft;
    void CloseInput()
    {
        if(InputLayer && Viewport.IsValid())
        {
            Viewport->RemoveViewportWidgetContent(InputLayer.ToSharedRef());
            if(FSlateApplication::IsInitialized()) FSlateApplication::Get().SetAllUserFocusToGameViewport();
        }
        InputLayer.Reset(); Viewport.Reset(); Draft.Reset();
    }
    bool ChatInput(APlayerController* PC)
    {
        if(InputLayer)
        {
            if(Draft->Done || !Lobby.IsValid() || PC->WasInputKeyJustPressed(EKeys::Escape))
            {
                FString Text=Draft->Value.TrimStartAndEnd().Left(120);
                CloseInput();
                if(!Text.IsEmpty())
                {
                    Msg M{};
                    FCStringAnsi::Strncpy(M.text,TCHAR_TO_UTF8(*Text),UE_ARRAY_COUNT(M.text));
                    Request(M);
                }
            }
            return true;
        }
        if(!Lobby.IsValid() || !Peer.IsValid() || !PC->WasInputKeyJustPressed(EKeys::T)) return false;
        auto* View=PC->GetWorld()->GetGameViewport();
        if(!View) return false;
        Viewport=View;
        Draft=MakeShared<FChatDraft>();
        TSharedPtr<SEditableTextBox> Box;
        InputLayer=SNew(SVerticalBox)
            +SVerticalBox::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(42,0,0,80)
            [
                SNew(SBox).WidthOverride(460)
                [
                    SAssignNew(Box,SEditableTextBox).HintText(FText::FromString(RIV_TEXT("Чат лобі")))
                    .OnTextCommitted_Lambda([Edit=Draft](const FText& Text,ETextCommit::Type Action)
                    {
                        if(Action==ETextCommit::OnEnter) Edit->Value=Text.ToString();
                        Edit->Done=true;
                    })
                    .OnKeyDownHandler_Lambda([Edit=Draft](const FGeometry&,const FKeyEvent& Key)
                    {
                        if(Key.GetKey()!=EKeys::Escape) return FReply::Unhandled();
                        Edit->Value.Reset(); Edit->Done=true;
                        return FReply::Handled();
                    })
                ]
            ];
        View->AddViewportWidgetContent(InputLayer.ToSharedRef(),100);
        FSlateApplication::Get().SetKeyboardFocus(Box,EFocusCause::SetDirectly);
        return true;
    }
    // The host chooses the entrants from actual positions, never from the
    // invitation list. A group away from the owner can drive its own course.
    bool StartGroup(RunState& Run,CarState& HostCar,int Event,uint64 Initiator)
    {
        if(!Host || Leader || Run.phase!=RivWay::Phase::Drive || Run.crash.Active() ||
           Event<1 || Event>=RivWay::EventCount) return false;
        const bool AtGate=RivWay::Group::CanEnter(Run,Event,HostCar);
        int Racers=int(AtGate);
        Each([&](uint64,Link& C)
        {
            C.inGroup=C.Ready() && !C.first && C.support.health>0 && !C.support.crash.Active() &&
                RivWay::Group::CanEnter(Run,Event,C.pair.other);
            if(C.inGroup) ++Racers;
        });
        auto* Starter=FindLink(Initiator);
        if(Initiator==Self ? !AtGate : (!Starter || !Starter->inGroup)) return false;
        if(AtGate)
        {
            if(!Run.StartEvent(Event,HostCar,Racers)) return false;
            Leader=Self;
        }
        else
        {
            Away=MakeUnique<RunState>(Starter->support);
            Away->phase=RivWay::Phase::Drive;
            if(!Away->StartEvent(Event,Starter->pair.other,Racers)) { Away.Reset(); return false; }
            Leader=Initiator;
        }
        Each([](uint64,Link& C){
            C.entrant={}; C.entrant.active=C.inGroup;
            C.entrant.previous={C.pair.other.x,C.pair.other.y};
            C.reported=false; C.receiptLife=0.;
        });
        Msg M{}; M.kind=Kind::Clear; M.event=Event;
        Request(M);
        return true;
    }
    void ReceiveMessage(Msg M,uint64 Id,RunState& Run,CarState& Car,bool Pause)
    {
        if(!M.Valid(Lobby.ConvertToUint64())) return;
        if(!Host)
        {
            if(Id==Owner.ConvertToUint64() && Names.Contains(M.author)) Announce(M);
            return;
        }
        auto* C=FindLink(Id);
        if(!C || !C->Ready() || M.kind==Kind::Clear) return;
        M.author=Id;
        const double Now=FPlatformTime::Seconds();
        if(M.kind==Kind::Text || M.kind==Kind::Invite)
        {
            double& Next=NextText.FindOrAdd(Id);
            if(Now<Next) return;
            Next=Now+.35;
        }
        if(M.kind==Kind::Invite)
        {
            if(Run.phase!=RivWay::Phase::Drive || Pause || Leader || Run.NearbyEvent(C->pair.other,90)!=M.event) return;
            M.serial=++OfferSerial;
        }
        if(M.kind==Kind::Start)
        {
            if(!Pause) StartGroup(Run,Car,M.event,Id);
            return;
        }
        Announce(M);
    }
    void Receive(RunState& Run,CarState& Car,bool Pause,double Now)
    {
        SteamNetworkingMessage_t* Messages[256];
        const int Count=SteamNetworkingMessages()->ReceiveMessagesOnChannel(Channel,Messages,256);
        for(int I=0;I<Count;++I)
        {
            auto* Data=Messages[I];
            const auto Id=Data->m_identityPeer.GetSteamID().ConvertToUint64();
            auto* C=FindLink(Id);
            const auto Bytes=Data->m_cbSize;
            auto Read=[&](auto& Packet){ FMemory::Memcpy(&Packet,Data->m_pData,Bytes); };
            if(C && Bytes==sizeof(Msg))
            {
                Msg M{}; Read(M); ReceiveMessage(M,Id,Run,Car,Pause);
            }
            else if(C && Host && Bytes==sizeof(RivWay::Group::Report))
            {
                RivWay::Group::Report P{}; Read(P);
                if(P.Valid() && P.input.link.sequence>C->pair.received && P.input.link.lobby==Lobby.ConvertToUint64())
                {
                    auto& Audit=Audits.FindOrAdd(Id);
                    auto* Neighbour=FindLink(P.neighbour);
                    const bool Valid=Audit.Plausible(P,*C,Away && C->inGroup ? *Away : Run,Car,
                        Neighbour && Neighbour!=C ? &Neighbour->pair.other : nullptr,RivWay::Group::Check(Checks),Now);
                    if(!Valid)
                    {
                        // Request reconciliation. Ignore unconfirmed actions and
                        // boosts but keep ordinary steering and brakes available.
                        P.input.request=C->key; P.input.boost=0;
                        if(Checks==3) P.input.pedal=0;
                    }
                    C->ReadKeys(P.input);
                }
            }
            else if(!Host && C && Bytes>0)
            {
                if(Bytes==sizeof(RivWay::SharedFrame))
                {
                    RivWay::SharedFrame P{}; Read(P); C->ReadWorld(P);
                }
                else if(Bytes==sizeof(RivWay::RoadObjects))
                {
                    RivWay::RoadObjects P{}; Read(P); C->ReadObjects(P);
                }
                else if(Bytes==sizeof(RivWay::DispatchFrame))
                {
                    RivWay::DispatchFrame P{}; Read(P); C->ReadEquipment(P);
                }
                else if(size_t(Bytes)>=offsetof(RivWay::Group::Batch,cars) && size_t(Bytes)<=sizeof(RivWay::Group::Batch))
                {
                    RivWay::Group::Batch P{}; Read(P);
                    if(P.Valid(Lobby.ConvertToUint64(),Bytes)) for(int J=0;J<P.count;++J)
                    {
                        const auto& Other=P.cars[J];
                        if(!Other.Valid() || Other.id==Self || Other.id==Id || !Names.Contains(Other.id)) continue;
                        auto& View=Remotes.FindOrAdd(Other.id);
                        if(View.Sequence>=P.seq) continue;
                        const auto Pose=Other.pose.Unpack();
                        if(!View.Sequence || Now-View.Seen>1. || FMath::Abs(Pose.x-View.Visible.x)+FMath::Abs(Pose.y-View.Visible.y)>60.)
                            View.Visible=Pose;
                        View.Target=Other; View.Sequence=P.seq; View.Seen=Now;
                    }
                }
            }
            Data->Release();
        }
    }
    Snapshot Pack(uint64 Id,const Link& C) const
    {
        const auto& V=C.pair.other;
        return {Id,RivWay::Pose::Pack(V),C.friendStyle,uint8(int(C.peerLights) | int(C.peerBoost)<<1),
            uint8(255.*RivWay::Limit(C.support.health/C.support.profile.Specs().armour,0.,1.)),
            uint8(V.flatMask),uint8(FMath::CeilToInt(V.flatTime*25.))};
    }
    void Display(const Snapshot& Info,const CarState& Car)
    {
        auto& D=Drivers.AddDefaulted_GetRef();
        D.Id=Info.id; D.Name=Names.FindRef(D.Id); D.Car=Car;
        D.Model=Info.style.model; D.Paint=Info.style.paint; D.Rims=Info.style.rims; D.Stripe=Info.style.stripe;
        D.Plate=ANSI_TO_TCHAR(Info.style.plate.data());
        D.Lights=(Info.flags&1)!=0; D.Boost=(Info.flags&2)!=0; D.Condition=Info.condition/255.;
    }
    void Interpolate(double Dt,double Now)
    {
        const double Alpha=1.-FMath::Exp(-Dt*18.);
        for(auto It=Remotes.CreateIterator();It;++It)
        {
            auto& View=It.Value();
            if(Now-View.Seen>1.25) { It.RemoveCurrent(); continue; }
            const auto& D=View.Target;
            const auto Goal=D.pose.Unpack();
            const auto From=View.Visible;
            const auto Advance=Goal.Direction()*(Goal.speed*FMath::Min(.11,Now-View.Seen));
            auto& V=View.Visible;
            V=Goal;
            V.x=From.x+(Goal.x+Advance.x-From.x)*Alpha;
            V.y=From.y+(Goal.y+Advance.y-From.y)*Alpha;
            V.heading=From.heading+std::remainder(Goal.heading-From.heading,2*RivWay::Pi)*Alpha;
            V.wheelAngle=From.wheelAngle+std::remainder(Goal.wheelAngle-From.wheelAngle,2*RivWay::Pi)*Alpha;
            V.flatTime=D.flat*.04; V.flatMask=D.mask;
            Display(D,V);
        }
    }
    void SendRoster(double Now)
    {
        if(Now<NextRoster || Additional.IsEmpty()) return;
        NextRoster=Now+(MemberCount>32 ? .1 : .05);
        ++Sequence;
        TArray<Snapshot> All;
        Each([&](uint64 Id,Link& C){ if(C.Ready()) All.Add(Pack(Id,C)); });
        Each([&](uint64 Id,Link& C)
        {
            if(!C.Ready()) return;
            RivWay::Group::Batch Batch{};
            Batch.room=Lobby.ConvertToUint64(); Batch.seq=Sequence;
            auto Flush=[&] {
                if(Batch.count) Send(Id,&Batch,int(Batch.Bytes()));
                Batch.count=0;
            };
            for(const auto& N:All)
            {
                if(N.id==Id) continue;
                // Remote dots need only two updates per second.
                if((Sequence%5)!=0 && FMath::Square(N.pose.x-C.pair.other.x)+FMath::Square(N.pose.y-C.pair.other.y)>600.*600.) continue;
                Batch.cars[Batch.count++]=N;
                if(Batch.count==UE_ARRAY_COUNT(Batch.cars)) Flush();
            }
            Flush();
        });
    }
    void GroupStep(RunState& Run,CarState& Car,double Dt,bool Pause)
    {
        if(Leader && ((Leader==Self && !Run.groupSize) || (Away && !FindLink(Leader))))
        { Leader=0; Away.Reset(); }
        if(Away)
        {
            auto& Pilot=*FindLink(Leader);
            auto& V=Pilot.pair.other;
            Pilot.time+=Dt; Pilot.pair.silence+=Dt;
            const auto K=Pilot.pair.silence<.35 ? Pilot.pair.remote : RivWay::Input{};
            if(!Pause && Pilot.pending && Pilot.key.target==RivWay::ChallengeKey::Device)
            { Away->Activate(Pilot.key.accept,V); Pilot.pending=false; }
            if(!Pause) Away->Drive(V,Dt,K.gas,K.Steering(),K.brake,K.nitro,Away->profile.Specs().tune,K.handbrake,K.pedal);
            Pilot.support.health=Away->health; Pilot.support.nitro=Away->nitro;
            Pilot.support.ammo=Away->ammo; Pilot.support.cooldown=Away->cooldown;
            Pilot.support.crash=Away->crash; Pilot.peerBoost=Away->boosting;
        }
        auto& Race=Away ? *Away : Run;
        TArray<Link*> Nearby;
        Each([&](uint64 Id,Link& C)
        {
            if(!Leader) C.inGroup=false;
            auto& Session=Away && C.inGroup ? *Away : Run;
            auto& Anchor=Away && C.inGroup ? FindLink(Leader)->pair.other : Car;
            if(C.first && C.pair.received && Nearby.Num())
            {
                auto Seed=Link::Behind(Session,Anchor);
                auto Lane=RivWay::Lane::Aligned(Seed);
                for(int J=0;J<200;++J)
                {
                    Lane.Ahead(-7.*(J/2)).Place(Seed,J%2 ? 2.35 : -2.35);
                    bool Free=true;
                    for(auto* Other:Nearby) if(std::hypot(Other->pair.other.x-Seed.x,Other->pair.other.y-Seed.y)<5.8) { Free=false; break; }
                    if(Free) break;
                }
                C.first=false; C.pair.other=Seed;
            }
            if(Id!=Leader) C.HostStep(Session,Anchor,Dt,Pause);
            if(C.parked || !C.pair.received || C.pair.silence>2.) return;
            if(C.inGroup && Id!=Leader) RivWay::Group::Track(C.entrant,Race,C.pair.other);
            if(!Pause && Session.phase!=RivWay::Phase::Intro) for(auto* Other:Nearby)
            {
                if(Away && (C.inGroup!=Other->inGroup || &C.pair.other==&Anchor || &Other->pair.other==&Anchor)) continue;
                Link::ResolveDrivers(C.support,C.pair.other,Other->support,Other->pair.other,Dt);
            }
            Nearby.Add(&C);
            if(&C!=&Convoy) Display(Pack(Id,C),C.pair.other);
        });
        if(!Leader) return;
        Race.groupSize=1; Race.groupAhead=0;
        Each([&](uint64 Id,Link& C){
            if(Id!=Leader && C.inGroup && C.Ready())
            {
                ++Race.groupSize;
                if(C.entrant.progress>Race.progress) ++Race.groupAhead;
            }
        });
        Each([&](uint64 Id,Link& C) {
            if(!C.inGroup || C.reported || (Race.phase!=RivWay::Phase::Results && !C.entrant.finished)) return;
            ++C.receipt.serial;
            C.receipt.finishTime=float(Race.elapsed+Race.penalty);
            C.receipt.resultPlace=uint8(Id==Leader ? FMath::Max(1,Race.result.place) : Place(Race,C,Id));
            C.receipt.resultMedal=uint8(C.entrant.finished ? FMath::Max(0,4-int(C.receipt.resultPlace)) : Race.result.medal);
            C.receiptLife=6.; C.reported=true;
        });
    }
    int Ahead(const RunState& Race,const Link& C,uint64 Id)
    {
        int Count=Race.progress>C.entrant.progress;
        Each([&](uint64 Other,Link& B){
            if(Other!=Id && Other!=Leader && B.inGroup && B.Ready() &&
              (B.entrant.progress>C.entrant.progress || (B.entrant.progress==C.entrant.progress && Other<Id))) ++Count;
        });
        return Count;
    }
    int Place(const RunState& Race,const Link& C,uint64 Id)
    {
        int Rank=1+Ahead(Race,C,Id);
        for(const auto& B:Race.bots) if(B.competitor && (B.finished || (B.active && B.progress>C.entrant.progress))) ++Rank;
        return Rank;
    }
    void PlayGroup(RunState& Run,CarState& Car,RivWay::Input Keys,double Dt,bool Pause)
    {
        Drivers.Reset();
        if(!Peer.IsValid() || (!Loopback && !SteamNetworkingMessages())) return;
        const double Now=FPlatformTime::Seconds();
        if(!Loopback) Receive(Run,Car,Pause,Now);
        if(Offer.sender && Offer.until<Now) { Offer={}; Reply=0; }
        if(Host) GroupStep(Run,Car,Dt,Pause);
        else
        {
            Convoy.GuestStep(Run,Car,Keys,Dt);
            Interpolate(Dt,Now);
            Prediction.Predict(Run,Convoy,Car,Keys,Dt);
            if(Prediction.active)
            {
                for(const auto& D:Drivers)
                    Prediction.ContactWith(D.Car,D.Model,Run.profile.selected,Dt,-4,D.Id,Run.profile.police,RivWay::InGarage(true,D.Model));
                Car=Prediction.predicted;
            }
            if(Convoy.pair.silence>20.) { Leave(RIV_TEXT("Зв’язок втрачено. Соло")); return; }
        }
        if(Now<SendAt && !(Away && Away->phase==RivWay::Phase::Results)) return;
        SendAt=Now+1./(MemberCount>32 ? 15. : 30.);
        if(!Host)
        {
            const auto Commands=Prediction.PacketFor(Convoy,Run,Car,Keys);
            Send(Owner.ConvertToUint64(),&Commands,sizeof(Commands));
            return;
        }
        Each([&](uint64 Id,Link& C)
        {
            if(!C.pair.received || C.pair.silence>10.)
            {
                // A send in both directions accepts the Steam Messages session.
                // Only send this handshake to a verified member of our room.
                if(Now>=Audits.FindOrAdd(Id).nextHello)
                {
                    const uint8 Hello=0;
                    Send(Id,&Hello,sizeof(Hello));
                    Audits.FindChecked(Id).nextHello=Now+.75;
                }
                return;
            }
            auto& S=Away && C.inGroup ? *Away : Run;
            C.lights=Convoy.lights; C.islandClock=Convoy.islandClock;
            if(&C!=&Convoy) C.objects.wind=Convoy.objects.wind;
            auto Frame=C.SendWorld(S,Car,Pause);
            Frame.checks=uint8(Checks);
            Frame.correction=uint8(Audits.FindOrAdd(Id).corrections);
            if(Leader && C.inGroup && Id!=Leader)
            {
                Frame.cleared=C.entrant.cleared;
                Frame.progress=float(FMath::Min(C.entrant.progress,S.Mission().metres));
                Frame.groupAhead=uint8(FMath::Min(S.groupSize-1,Ahead(S,C,Id)));
            }
            if(S.groupSize && !C.inGroup)
            {
                // Nonentrants keep driving, including their GPS and camera.
                Frame.event=Frame.cleared=Frame.grid=Frame.groupSize=Frame.groupAhead=0;
                Frame.phase=int(RivWay::Phase::Drive);
                Frame.countdown=Frame.progress=Frame.elapsed=0;
                Frame.match.entered=Frame.match.finished=0;
                Frame.match.gates=0; Frame.match.guestProgress=0;
            }
            Frame.driver.style=RivWay::DriverStyle::Pack(Run.profile);
            const auto Objects=C.SendObjects(S,Car);
            const auto Equipment=C.SendEquipment(S,Car);
            Send(Id,&Frame,sizeof(Frame));
            Send(Id,&Objects,sizeof(Objects));
            Send(Id,&Equipment,sizeof(Equipment));
        });
        SendRoster(Now);
        if(Away && Away->phase==RivWay::Phase::Results) { Leader=0; Away.Reset(); }
    }
