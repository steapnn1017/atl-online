FROM mcr.microsoft.com/dotnet/sdk:10.0 AS build
WORKDIR /src
COPY AtlantaBackend.csproj ./
RUN dotnet restore AtlantaBackend.csproj
COPY . ./
RUN dotnet publish AtlantaBackend.csproj --configuration Release --no-restore --output /out

FROM mcr.microsoft.com/dotnet/aspnet:10.0
WORKDIR /app
COPY --from=build /out ./
RUN addgroup --system --gid 10001 app && adduser --system --uid 10001 --ingroup app app
USER app
EXPOSE 8080
ENTRYPOINT ["dotnet", "AtlantaBackend.dll"]
