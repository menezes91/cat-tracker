export type DeviceState = {
  deviceId: string;
  name: string | null;
  home: boolean | null;
  batt: number | null;
  lastSeen: string | null;
  lastFixAt: string | null;
  lat: number | null;
  lon: number | null;
};

export type TrackPoint = {
  epoch: number;
  lat: number;
  lon: number;
  hdop: number | null;
  sats: number | null;
  batt: number | null;
};
