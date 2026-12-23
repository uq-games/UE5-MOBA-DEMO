#pragma once

#include "CoreMinimal.h"

// Client time in seconds. Network latency affects confirmation of an admitted swing only.
struct FMobaComboWindow
{
	static constexpr double InputSeconds = .22;
	double Expires = 0.;
	double Contact = 0.;
	double ConfirmBy = 0.;

	void Open(double Now)
	{
		Expires = Now + InputSeconds;
		Contact = ConfirmBy = 0.;
	}

	bool CanAdmit(double PredictedContact) const
	{
		return PredictedContact > 0. && PredictedContact <= Expires;
	}

	// A recent packet can see a delay spike before the connection and PlayerState averages do.
	// Sample only at admission. Later packet arrivals cannot keep a pending request alive.
	static double RoundTrip(double PingSeconds, double AverageSeconds, double PacketSeconds)
	{
		return FMath::Max3(PingSeconds, AverageSeconds, PacketSeconds);
	}

	void Admit(double PredictedContact, double RoundTripSeconds)
	{
		check(CanAdmit(PredictedContact));
		Contact = PredictedContact;
		ConfirmBy = Contact + FMath::Clamp(3. * RoundTripSeconds + .12, .12, .90);
	}

	bool Expired(double Now) const { return Now > FMath::Max(Expires, ConfirmBy); }
	void Acknowledge() { ConfirmBy = 0.; }
};
